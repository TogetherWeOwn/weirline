"""Check the same delivery, a mid-round departure, the choice and the final readback."""
from pathlib import Path
import re

import build_info
import walk
from drivers import VIEW, require
from trial import events, numbers

CHANGE = re.compile(r"WL ward player=(\d+) seen=(\d+) action=(\d+) reply=(\d+) phase=(\d+) "
                    r"loose=(\d+) lead=(\d+) result=(\d+)$")
VIEWED = re.compile(r"WL viewed step=(\d+) actor=(-?\d+) cap=(\d+) source=(\d+) decision=(\d+)$")
CARD = re.compile(r"WL card name=(\w+) step=(\d+) stop=(\d+)$")


def check_records(lines, case):
    pilot = lines["pilot"]
    host = lines.get("host", pilot)
    actor = int(next(events(pilot, "view", VIEW))[0])
    changes = numbers(host, "ward", CHANGE)
    actions = [0, 1, 2 if case == 1 else 3, 4, 5, 6, 8 if case == 1 else 7, 9 if case == 1 else 10]
    views = [(0, -1, 0, 0, 0)]
    expected = []
    for step, action in enumerate(actions, 1):
        cap = int(step >= 3 and case == 1)
        source = (2 if case == 1 else 1) if step >= 7 else 0
        decision = case if step == 8 else 0
        expected.append((actor, step-1, action, 0, step, cap, source, decision))
        views.append((step, actor, cap, source, decision))
    require(changes == expected, "Skipped, repeated, refused or altered clinic action")
    for role, rows in lines.items():
        if role != "host":
            require(numbers(rows, "viewed", VIEWED) == views, f"Clinic state differed on {role}")
    return changes


def check(lines, case, folder: Path, size):
    changes = check_records(lines, case)
    pilot = lines["pilot"]
    marker, = [i for i, line in enumerate(pilot) if line.endswith(f"WL start round={case}")]
    visit = pilot[marker:]
    selected, clue = ("One", "Two") if case == 1 else ("Two", "One")
    keys = ["E","D","E","E","A","E",selected,"Q","E","W","E","S","E","E","E",clue,"E","E",
            selected,"E","E","E"]
    require(list(events(visit, "key", walk.KEY)) ==
            [(key, state) for key in keys for state in ("down", "up")], "Missing clinic input")
    require(any(line.endswith("WL round images=16 pages=26 sounds=8") for line in pilot), "Clinic kit unavailable")
    source = 2 if case == 1 else 1
    expected = [("arrival",0,0), ("line",0,1), ("water",1,1), ("flask",2,1), ("tag",2,2),
                ("bed",3,2), ("book",3,3), ("signed",4,3), ("door",4,0), ("morning",5,0),
                ("dial",5,3), ("count",6,3), ("source",6,source), ("found",7,source),
                ("choice",7,3), ("result",8,3), ("yard",8,0)]
    photos = [(n,int(i),int(j)) for n,i,j in events(visit, "card", CARD)]
    require(photos == expected, "Unexpected location or shift")
    take = folder / "ward"
    names = walk.check_frames(take, size, ["walk.png"] + [n+".png" for n,_,_ in photos])
    mask = 255 if case == 1 else 191
    require([row.split("WL room mix=")[1] for row in pilot if "WL room mix=" in row] ==
            [f"{mask} muted=1"], "Clinic cues incomplete")
    proof = dict(actions=changes, keys=keys, frames={n: build_info.digest(take/n) for n in names},
                 mix=mask, sound=walk.save_take(take, visit))
    yard = pilot[:marker] + [line for line in visit if not ("WL key " in line or "WL take " in line)]
    return proof, yard
