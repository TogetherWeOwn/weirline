"""Replay a test locker independently, then check the rendered trip and its receipts."""
from pathlib import Path
import re
import sqlite3

import build_info
import walk
from dev import ROOT
from drivers import VIEW, require
from trial import events, numbers

TRANSFER = re.compile(r"WL transfer seq=(\d+) trip=(\d+) kind=(\d+) actor=(-?\d+) item=(\d+) link=(\d+)$")
COMMAND = re.compile(r"WL core actor=(\d+) intent=(\d+) seen=(\d+) x=(-?\d+) y=(-?\d+) result=(\d+) rev=(\d+)$")
PULSE = re.compile(r"WL surge actor=(\d+) effect=(\d+) x=(-?\d+) y=(-?\d+) rev=(\d+)$")
SNAP = re.compile(r"WL haul name=(\w+) x=(-?\d+) y=(-?\d+) serial=(\d+) place=(\d+) vent=(\d+)$")
SHELF = re.compile(r"WL shelf rev=(\d+) serial=(\d+) place=(\d+) carrier=(-?\d+) raw=(\d+) clean=(\d+) worn=(\d+) vent=(\d+)$")


def load(root: Path, book: str):
    require(re.fullmatch("[0-9A-F]{32}",book), "Only disposable lockers may be inspected")
    path = root / "Saved" / "Depot" / f"test-{book}.sqlite"
    if not path.exists():
        return []
    db = sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True, timeout=1)
    try:
        require(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)], "Broken locker file")
        return db.execute("SELECT seq, trip, kind, actor, item, link FROM transfers ORDER BY seq").fetchall()
    finally:
        db.close()


def inventory(rows):
    trip = 0
    deliveries = set()
    raw, clean, worn, spent = set(), set(), {}, {}
    for number, row in enumerate(rows,1):
        seq, run, kind, actor, item, link = row
        require(all(type(i) is int for i in row) and seq == number and kind in range(8)
                and -1 <= actor < 2**31 and (kind == 6 or not link), "Invalid receipt")
        if kind == 0:
            require((seq,actor,item) == (run,-1,0), "Broken trip boundary")
            trip = run
            clean.update(worn.values())
            worn.clear()
            continue
        require(run == trip and trip > 0 and (actor == -1) == (kind == 6), "Invalid trip or actor")
        if kind == 1:
            require(trip not in deliveries and item == seq, "Duplicate or substituted delivery")
            deliveries.add(trip)
            raw.add(item)
        elif kind == 2:
            require(item in raw, "Impossible refit")
            raw.remove(item)
            clean.add(item)
        elif kind == 3:
            require(item in clean and actor not in worn, "Impossible equip")
            clean.remove(item)
            worn[actor] = item
        elif kind == 6:
            require(spent.get(item) == link, "No matching spend to correct")
            del spent[item]
            clean.add(item)
        else:
            require(worn.get(actor) == item, "Wrong person relinquished filter")
            del worn[actor]
            if kind == 5:
                spent[item] = seq
            else:
                clean.add(item)
    return raw, clean, worn, spent


def check_paper(rows, before, actor, case):
    raw, clean, worn, spent = inventory(before)
    clean.update(worn.values())
    require(not raw and (case != 2 or clean), "Use a fresh locker or complete the earlier refit first")
    trip = len(before)+1
    bank = trip + (3 if case == 2 else 1)
    ops = [(0,-1,0)]
    if case == 2:
        first = min(clean)
        clean.remove(first)
        ops.extend([(3,actor,first),(5,actor,first)])
        spent[first] = trip+2
    clean.add(bank)
    ops.extend([(1,actor,bank),(2,actor,bank),(3,actor,min(clean)),(4,actor,min(clean))])
    expected = [(n,trip,k,a,t,0) for n,(k,a,t) in enumerate(ops,trip)]
    require(rows == expected, f"Unexpected transfer history {rows}")
    require(inventory(before+rows) == (set(),clean,{},spent), "Unexpected stock after return")
    return len(clean)


def check_journey(host, actor, case):
    commands = numbers(host,"core",COMMAND)
    signals = numbers(host,"surge",PULSE)
    effect = {1:3, 2:4, 3:2}[case]
    require([(who,v) for who,v,*_ in signals] == [(actor,1),(actor,effect)], "Unexpected surge")
    _,_,x,y,_ = signals[0]
    require(520 <= x <= 615, "Warning at wrong location")
    _,_,x,y,_ = signals[1]
    require(abs(x) <= 255 and (abs(y) > 164) == (case == 3), "Unexpected lane at release")
    expected = ([(4,0)] if case == 2 else []) + [(0,0),(1,0),(0,0),(3,2)]
    if case == 1:
        expected += [(0,3),(0,0)]
    expected += [(2,0),(3,0),(4,0),(5,0)]
    require([(who,i,r) for who,i,_,_,_,r,_ in commands] == [(actor,i,r) for i,r in expected],
            "Unexpected command, holder or result")
    for who,intent,seen,x,y,result,rev in commands:
        require(rev == seen + (result == 0), "Stale request accepted or success ignored")
        if intent >= 2:
            require(((x+950)**2 + y*y <= 185**2) == (result == 0), "Locker usable away from depot")
    return commands, signals


def check_cargo(pilot):
    loose = carried = False
    pending = None
    for line in pilot:
        if "WL return frame=" in line:
            require(pending is None, "Two return frames overlap")
            pending = line.split("WL return frame=", 1)[1]
        if "WL key " in line:
            require(pending is None, "The next input arrived during a return capture")
        if "WL loose core=" in line:
            loose = line.endswith("=1")
        if "WL carried core=" in line:
            carried = line.endswith("=1")
        if snap := SNAP.search(line):
            require(pending == snap[1], "Return frame completed out of order")
            pending = None
            place = int(snap[5])
            require((loose,carried) == (place == 1,place == 2),
                    f"Cargo drawing differs from the locker at {snap[1]}")
    require(pending is None, "A return frame did not finish")


def check(lines, case, folder, size, before, book):
    pilot = lines["pilot"]
    check_cargo(pilot)
    host = lines.get("host",pilot)
    actor = int(next(events(pilot,"view",VIEW))[0])
    commands, signals = check_journey(host,actor,case)
    ledger = numbers(host,"transfer",TRANSFER)
    stock = check_paper(ledger,before,actor,case)
    if book:
        require(load(ROOT, book) == before + ledger, "Database differs from server receipts")
    by_role = {}
    for role,rows in lines.items():
        if role == "host":
            continue
        shelf = numbers(rows,"shelf",SHELF)
        require(shelf and shelf[0][1] == len(before)+1 and
                shelf[-1][1:] == (ledger[-1][0],3,-1,0,stock,0,signals[-1][1]) and
                any(r[2:4] == (2,actor) for r in shelf), f"Incorrect locker or delivery on {role}")
        require(all(a[0] <= b[0] and a[1] <= b[1] for a,b in zip(shelf,shelf[1:])), "State reversal")
        by_role[role] = shelf
    if "mate" in by_role:
        require(by_role["pilot"] == by_role["mate"], "Observer and carrier disagree on a transfer")
    point, = [i for i,line in enumerate(pilot) if line.endswith(f"WL start home={case}")]
    travel = pilot[point:]
    controls = ["B","Q","B","C"] + {1:["S","B","B","S"],2:["S"],3:["A","S","D","S"]}[case] + ["B","C","B","B"]
    keys = [(key,state) for key in controls for state in ("down","up")]
    require(list(events(travel,"key",walk.KEY)) == keys, "Missing or unexpected return controls")
    photos = list(events(travel,"haul",SNAP))
    stages = ["find","loaded","setdown","warning"] + (["burst","cool"] if case == 1 else ["clear"])
    stages += ["depot","banked","rebuilt","worn"]
    require([p[0] for p in photos] == stages, "Missing return capture")
    expected = [1,2,1,2] + ([1,1] if case == 1 else [2]) + [2,3,3,3]
    require([int(p[4]) for p in photos] == expected, "Wrong hands in capture")
    take = folder/"home"
    names = walk.check_frames(take,size,[n+".png" for n in stages])
    require([line.split("WL pressure ")[1] for line in pilot if "WL pressure " in line]
            == ["cues=6 filter=1"], "Incomplete depot art or effects")
    # Bank latch, pressure valve, bench, strap and the reaction for this lane.
    mix = (1<<4) | (1<<8) | (1<<12) | (1<<13) | (1<<{1:9,2:10,3:11}[case])
    require([line.split("WL room mix=")[1] for line in travel if "WL room mix=" in line]
            == [f"{mix} muted=1"], "Incomplete warning, surge or locker audio")
    proof = dict(book=book, case=case, controls=controls, commands=commands, signals=signals,
                 transfers=ledger, stock=stock, views=by_role, plates=photos,
                 frames={n:build_info.digest(take/n) for n in names}, mix=mix, sound=walk.save_take(take,travel))
    prefix = pilot[:point]
    if case == 2:
        start, = [i for i,line in enumerate(prefix) if line.endswith("WL start gear")]
        first, = [i for i,line in enumerate(prefix) if "WL plate name=arrival " in line]
        require(start < first and list(events(prefix[:first],"key",walk.KEY)) == [("B","down"),("B","up")],
                "Filter not fitted before departure")
        prefix = [line for line in prefix[:first] if "WL key " not in line] + prefix[first:]
        marker, = [i for i,line in enumerate(prefix) if "WL start round=" in line]
        require([line.split("WL room mix=")[1] for line in prefix[:marker] if "WL room mix=" in line]
                == ["8192 muted=1"], "Missing equipment sound before the clinic")
        prefix = [line for line in prefix[:marker] if "WL room mix=" not in line] + prefix[marker:]
    return proof, prefix + [line for line in travel if not any(t in line for t in ("WL key ","WL take ","WL room mix="))]


def new_trip(pilot, book, folder, size, build):
    import fieldnotes
    from drivers import verify_processes
    verify_processes({"pilot":pilot},False)
    cut, = [i for i,line in enumerate(pilot) if line.endswith("WL crossing complete path=direct")]
    first, second = pilot[:cut+1], pilot[cut+1:]
    require([line.split("WL next trip serial=")[1] for line in second if "WL next trip serial=" in line]
            == ["5"], "No unique restart from the banked state")
    require([line.split("WL departure equipped serial=")[1] for line in second if "WL departure equipped serial=" in line]
            == ["7"], "Stored filter did not come back")
    require(list(events(second,"key",walk.KEY)) == [("N","down"),("B","down"),("B","up")], "Bad replay controls")
    require(len(list(events(second,"view",VIEW))) == 1, "Missing or unexpected motor change")
    user, rev, phase, owner, x, y = next(events(second,"view",VIEW))
    require((rev,phase,owner,x,y) == ("0","0","-1","-950","0"), "Pump did not reset")
    more = numbers(second, "transfer", TRANSFER)
    require(more == [(6,6,0,-1,0,0),(7,6,3,int(user),2,0)], "Unrelated or missing transfer on restart")
    record = load(ROOT,book)
    require(record == numbers(first,"transfer",TRANSFER) + more and
            inventory(record) == (set(),set(),{int(user):2},{}), "Restart changed credit")
    ids = fieldnotes.launch_records(pilot,"home")
    require(len(ids)==2, "Two trips must produce two records")
    reports = []
    for name in ids:
        row = fieldnotes.read_native(ROOT / "Saved" / "Playtests" / "script" / name)
        require(row["build"]==build and row["complete"] and row["origin"]=="script", "Incomplete replay record")
        path, report = fieldnotes.save(row,folder/"reports")
        reports.append([name,report["samples"],str(path.relative_to(folder))])
    walk.check_frames(folder/"home",size,["depart.png"])
    return dict(transfers=more, recordings=reports, image=build_info.digest(folder/"home/depart.png")), first
