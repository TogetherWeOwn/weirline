"""Drive the station using bound keys. Compare each replicated handoff with the host."""
from __future__ import annotations

import json
from pathlib import Path
import re
import subprocess as sp
from typing import NamedTuple
import uuid

import build_info
import pad
import walk
import workshop
from dev import ROOT, REVISION, start_editor
from drivers import VIEW, SIMULATION, require, crew, verify_processes
from history import ORDER, STATE
from trial import numbers, events
from station_record import ASSIST, LINE, FIELDS, STATION, host_records

TRIAGE = re.compile(r"WL triage self=(\d+) " + FIELDS)
ACTIVE = re.compile(r"WL owner active x=(-?\d+) y=(-?\d+) rev=(\d+)$")
SCENE = re.compile(r"WL scene name=(\w+) x=(-?\d+) y=(-?\d+) rev=(\d+) motor=(\d+)$")
AID_REPLY = re.compile(r"WL aidreply result=(\d+)$")
GESTURES = re.compile(r"WL gestures mask=(\d+) muted=1$")


class Case(NamedTuple):
    revision: int
    stage: int
    patient: int
    tow: int
    x: int
    y: int
    opened: int
    up: int
    pack: int
    holder: int
    bx: int
    by: int
    action: int


def check_case(states, helpers, mode, treat, transfer):
    lost, opened = mode != "aid", mode == "contested"
    require(states, "Missing casualty record")
    patient, pilot = states[0].patient, helpers["pilot"]
    actions = [255]
    if transfer:
        require(patient == helpers["owner"] and len(set(helpers.values())) == 3, "Wrong crew identities")
        actions += [1, 2]
    else:
        require(patient == 2147483647, "Missing solo stand-in")
    actions += [0] if treat else [1, 2, 1, 3]
    if opened:
        actions += [4, 2, 4, 5]
    if transfer and lost:
        actions += [7] if opened else [7, 4, 5]
    require([s.action for s in states] == actions, "Wrong sequence of accepted transfers")
    base = 2 if lost else 1
    stage, site, tow = 3 if lost else 1, (-506, 0), -1
    up, pack, holder = 0, 0, -1
    bag = site if lost else (0, 0)
    for index, state in enumerate(states):
        action = state.action
        if action == 1:
            tow = helpers["first"] if transfer and index == 1 else pilot
        elif action == 2 and tow >= 0:
            tow = -1
            site = state.x, state.y
            lo, hi = (-235, -40) if transfer and index == 2 else (170, 345)
            require(lo <= site[0] <= hi and abs(site[1]) <= 105, "Casualty released outside the walking lane")
        elif action in (0, 3):
            tow = -1
            stage = 4 if lost else 2
            if action == 3:
                site = (950, 0)
        elif action == 7:
            up = 1
        elif action == 4:
            pack, holder = 2, pilot if opened else patient
        elif action == 2:
            pack, holder = 1, -1
            bag = state.bx, state.by
            require(765 <= bag[0] <= 1050 and abs(bag[1]) < 120, "Dropped pack left the desk")
        elif action == 5:
            pack, bag = 3, (950, 0)
        if lost and not pack:
            bag = site
        expected = Case(base + index, stage, patient, tow, *site, int(opened), up, pack, holder, *bag, action)
        require(state == expected, f"Bad station record {state}, expected {expected}")


def check_requests(host, lines, helpers, states, mode, treat, transfer):
    protected, opened = mode == "protected", mode == "contested"
    pilot = helpers["pilot"]
    expected = []
    if transfer:
        expected = [("owner", 1, 3), ("first", 1, 0)]
    plan = [(1, 4)]
    if protected:
        plan += [(4, 7)]
    plan += [(0, 0)] if treat else [(1, 0), (2, 0), (1, 0), (3, 0)]
    if protected:
        plan += [(4, 7)]
    elif opened:
        plan += [(4, 0), (2, 0), (4, 0), (5, 0)]
    expected += [("pilot", a, r) for a, r in plan]
    if transfer and mode != "aid":
        expected += [("owner", 7, 0), ("owner", 4, 5 if opened else 0)]
        if protected:
            expected += [("owner", 5, 0)]
    calls = numbers(host, "assist", ASSIST)
    require(len(calls) == len(expected), "Wrong number of aid attempts")
    k = 0
    for (who, action, seen, x, y, result), (role, intent, reply) in zip(calls, expected):
        before = states[k]
        require((who, action, seen, result) == (helpers[role], intent, before.revision, reply),
                f"Wrong aid decision for {role} at {seen}: {action}/{result}")
        if result == 0:
            after = states[k+1]
            require(after.action == action, "Intent committed as another action")
            if action in (1, 0, 4, 5, 3):
                goal = (950, 0) if action in (3, 5) else (
                    (before.bx, before.by) if action == 4 else (before.x, before.y))
                require((goal[0]-x)**2+(goal[1]-y)**2 <= 185**2, "Action accepted outside reach")
            if action == 2:
                target = (after.bx, after.by) if before.pack == 2 else (after.x, after.y)
                require(target == (x, y), "Release moved the load")
            k += 1
            if role == "first":
                k += 1
    require(k == len(states)-1, "Unexplained transition")
    for role in helpers:
        replies = [r for source, _, r in expected if source == role]
        require(numbers(lines[role], "aidreply", AID_REPLY) == [(r,) for r in replies], f"Wrong reply to {role}")
    released = [(helpers["first"], states[2].x, states[2].y)] if transfer else []
    require(numbers(host, "letgo", LINE) == released, "Disconnect did not release exactly once at the last site")
    motor = numbers(host, "order", ORDER)
    gear = [(0,0,0),(1,1,0)] + ([] if treat else [(0,2,3)])
    require([(who,a,v,result) for who,a,v,_,_,result in motor] == [(pilot,*entry) for entry in gear],
            "Motor was duplicated or taken with hands full")
    require(numbers(lines["pilot"], "reply", walk.REPLY) == [(v[2],) for v in gear], "Missing motor reply")
    pad = motor[0][3:5]
    require(pad == motor[1][3:5] and pad[0] in (-1042,-858) and abs(pad[1]) == 92, "Unexpected load site")
    freight = [(0,0,-1,-950,0),(1,1,pilot,0,0),(2,0,-1,*pad)]
    require([tuple(map(int, row[:5])) for row in events(host,"state",STATE)] == freight,
            "Unexpected motor state")
    for role in helpers:
        observed = numbers(lines[role],"view",VIEW)
        wanted = freight[:1] if role=="first" else freight
        require(observed == [(helpers[role], *row) for row in wanted], f"Wrong motor on {role}")
    return calls, motor


def verify(lines, mode, size, treat, transfer, impaired):
    verify_processes(lines, impaired)
    host = lines["host"] if transfer else lines["pilot"]
    pilot = lines["pilot"]
    states = [Case(*row) for row in numbers(host, "station", STATION)]
    helpers = {}
    for role in (["pilot", "owner", "first"] if transfer else ["pilot"]):
        records = numbers(lines[role], "triage", TRIAGE)
        require(records, f"No station state on {role}")
        helpers[role] = records[0][0]
        expected = states[2:] if transfer and role == "pilot" else states[:2] if role == "first" else states
        require(records == [(helpers[role], *s) for s in expected], f"Report mismatch on {role}")
    check_case(states, helpers, mode, treat, transfer)
    calls, motor = check_requests(host, lines, helpers, states, mode, treat, transfer)
    names = ["call", "busy", "patient"]
    keys = ["E","F","Q","W"]
    sounds = 4 if treat else (2 | 8 | 16)
    if mode == "protected":
        names.append("seal")
        keys.append("B")
    if treat:
        keys.append("H")
    else:
        names += ["towing", "rest", "clinic"]
        keys += ["F","E","W","Q","F","W","F"]
    if mode == "aid":
        names += ["tended"]
        if not treat:
            sounds |= 32
    else:
        names += ["returned"]
        keys.append("B")
        if mode == "contested":
            names += ["carried", "loose"]
            keys += ["Q", "B", "B"]
        if mode == "contested" or transfer:
            sounds |= 1
    names += ["outcome"]
    actual = list(events(pilot,"scene",SCENE))
    require([row[0] for row in actual] == names, "Missing or out-of-order scene")
    require([int(s[-1]) for s in actual] == [0,1] + [2]*(len(names)-2), "Wrong motor in scene")
    require([b for b, edge in events(pilot,"key",walk.KEY) if edge == "down"] == keys, "Wrong rescue inputs")
    require([b for b, edge in events(pilot,"key",walk.KEY) if edge == "up"] == keys, "Stuck rescue controls")
    require(numbers(pilot, "gestures", GESTURES) == [(sounds,)], "Missing or unexpected station audio")
    if transfer:
        owner = lines["owner"]
        resumed = numbers(owner, "owner active", ACTIVE)
        require(len(resumed) == 1 and resumed[0][2] == states[-1].revision, "Patient never resumed")
        require(resumed[0][1] > 100 if mode == "aid" else resumed[0][0] >= 765, "Wrong recovery site")
        other = ["waiting"] + ([] if mode == "aid" else ["return"])
        require([row[0] for row in events(owner,"scene",SCENE)] == other, "Missing owner view")
        names += other
    role = "relief-treat" if treat else "relief-haul"
    require([r.split("WL relief complete ")[1] for r in pilot if "WL relief complete " in r] ==
            [f"role={role} rev={states[-1].revision}"], "Incomplete relief exercise")
    return {"station": mode, "route": role, "runners": helpers, "handoff": transfer,
            "decisions": calls, "motor": motor, "states": [s._asdict() for s in states],
            "frames": [name+".png" for name in names], "screen": size,
            "sound": {"gestures": sounds, "muted": True}, "simulation_requested": SIMULATION if impaired else {}}


def exercise(ue: Path, env, mode, frames, port, treat, transfer, impaired):
    build = build_info.verified(ROOT, ue, REVISION)
    art = workshop.verify()
    bank = workshop.verify_station(art["layout"])
    folder = ROOT / "Saved" / "Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Station proof:", folder, flush=True)
    role = "relief-treat" if treat else "relief-haul"
    size = walk.SIZES[frames]
    log = folder / "pilot.log"
    if transfer:
        with crew(ue, env, port, folder, impaired, station=mode) as game:
            game.launch("owner", "relief-owner", size)
            game.until("injured courier", lambda: game.has("owner", "WL aidreply result=3"))
            game.launch("first", "relief-break")
            game.until("loaded tow line", lambda: game.has("first", "WL line interrupted") and
                       game.has("owner", " action=1"))
            game.stop("first")
            game.until("release and witness", lambda: game.has("host", "WL letgo ") and
                       any(row.endswith(" action=2") for row in game.captured["owner"]))
            game.launch("pilot", role, size)
            game.until("recovery complete", lambda: game.has("pilot", "WL relief complete ") and
                       game.has("owner", "WL owner active "))
            game.finish("pilot")
            lines = game.captured
    else:
        command = start_editor(ue, "solo", port, False, log, role, size, station=mode)
        command.remove("-nosound")
        command += ["-WLCheckMix", "-UseFixedTimeStep", "-FixedSeed", "-FPS=30", "-DeterministicAudio"]
        with (folder / "pilot.stdout").open("xb") as out:
            sp.run(command, cwd=ROOT, env=env, stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
                   check=True, timeout=600, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
        lines = {}
    lines["pilot"] = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    proof = verify(lines, mode, size, treat, transfer, impaired)
    pad.verify(lines["pilot"], proof)
    if transfer and "pad" in proof:
        proof["team_pad"] = {who: pad.readings(lines[who]) for who in ("first", "owner")}
    for who in (["pilot", "owner"] if transfer else ["pilot"]):
        workshop.confirm(ROOT, art, lines[who])
        expected = "WL stationkit bytes={bytes} clips={takes}".format(**bank)
        require([r[r.index("WL stationkit "):] for r in lines[who] if "WL stationkit " in r] == [expected],
                "Missing station artwork or sound")
    require(workshop.verify_station(art["layout"]) == bank, "Station kit changed during play")
    names = walk.check_frames(folder, size, proof["frames"])
    proof["frames"] = {name: build_info.digest(folder / name) for name in names}
    proof["sound"]["take"] = walk.save_take(folder, lines["pilot"])
    from check import rules
    history = folder / "station.txt"
    records = host_records(lines.get("host", lines["pilot"]))
    history.write_text("\n".join(records) + "\n", encoding="utf-8")
    proof["replayed"] = rules(False, tests=False, station_trace=history)
    proof["history"] = build_info.digest(history)
    require(build == build_info.verified(ROOT, ue, REVISION), "Build changed during play")
    proof.update(commit=sp.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                 build=build, workshop=art, bank=bank)
    (folder / "pass.json").write_text(json.dumps(proof, indent=2)+"\n", encoding="utf-8")
    print("PASS relief", mode, role, proof["runners"], len(names), "frames", flush=True)
