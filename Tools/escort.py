"""One unarmed carrier and one armed escort must agree on every handoff and every shot."""
from __future__ import annotations

from drivers import VIEW, SIMULATION, require, verify_processes
from trial import KIT, MIX, OBSERVE, PLATE, POINTER, SERVER, WATCH, events, motor, numbers, verify_views
import walk


def controls(lines, keys):
    actual = [("+" if state == "down" else "-") + k for k, state in events(lines, "key", walk.KEY)]
    require(actual == keys, "Missing, duplicate or wrong partner input")


def contacts(host, escort):
    result = []
    actual = numbers(host, "crossing", SERVER)
    require(len(actual) == 3, "Expected one warning and two shots")
    for step, event in enumerate(actual, 1):
        seq, kind, who, hit, x, y, tx, ty, surface, blocked, resolve = event
        require(seq == step and hit == -1 and not blocked and resolve == 3-step,
                "Unexpected recipient, sequence or remaining strength")
        if step == 1:
            require((who,kind,x,y,surface) == (-1,6,250,142,0), "Warning source changed")
        else:
            require((who,kind,tx,ty,surface) == (escort,5,250,142,3) and -590 < x < -420 and abs(y)==92,
                    "The wrong player, lane or target produced the hit")
        result.append((seq,kind,who,surface,blocked))
    return result


def verify_escort(lines, size, impaired):
    require(set(lines) == {"host", "pilot", "mate"}, "Two clients need a separate host")
    verify_processes(lines, impaired)
    host, pilot, mate = (lines[name] for name in ("host", "pilot", "mate"))
    carrier, states = motor(host, True)
    ids = {}
    for who in ("pilot", "mate"):
        records = list(events(lines[who], "view", VIEW))
        require([r[1:] for r in records] == states, f"Wrong motor history on {who}")
        identity = int(records[0][0])
        require(identity >= 0 and all(int(v[0]) == identity for v in records), "Identity changed")
        ids[who] = identity
    escort = ids["pilot"]
    require(ids["mate"] == carrier and escort != carrier, "Both jobs assigned to the same courier")
    sequence = contacts(host, escort)
    require(numbers(host, "kit", KIT) == [(escort,4,0,0), (escort,3,0,0)], "Wrong shooter or load")
    warnings = [(2,-1), (2,escort), (1,-1), (0,-1)]
    require(numbers(host, "watch", WATCH) == warnings, "Lookout did not target the escort or withdraw")
    for who, player in ids.items():
        verify_views(lines[who], sequence)
        require(numbers(lines[who], "observe", OBSERVE) == [(player,*v) for v in warnings],
                f"Wrong warning on {who}")
    controls(pilot, ["+W", "-W"] + ["+LeftMouseButton", "-LeftMouseButton"] * 2 + ["+W", "-W"])
    controls(mate, ["+E", "-E", "+W", "-W", "+E", "-E"])
    shots = numbers(pilot, "pointer", POINTER)
    require(len(shots)==2 and all((w,h)==size and 0<=x<w and 0<=y<h for x,y,w,h in shots),
            "An aim point fell outside the camera")
    require(numbers(mate, "reply", walk.REPLY)==[(0,),(0,)] and not numbers(pilot, "reply", walk.REPLY),
            "Wrong cargo response")
    require([r.split("WL porter ")[1] for r in mate if "WL porter " in r] ==
            ["moving remaining=1", "complete rounds=5"], "No movement under cover or wrong load")
    require([r.split("WL crossing complete ")[1] for r in pilot if "WL crossing complete " in r] ==
            ["path=escort"], "Escort did not finish")
    plates = list(events(pilot, "plate", PLATE))
    names = ["arrival", "porter", "decoy", "pause", "clear", "together", "flow"]
    require([p[0] for p in plates] == names and
            [tuple(map(int,p[3:])) for p in plates] ==
            [(5,2,0), (5,2,1), (5,2,1), (4,1,1), (3,0,1), (3,0,1), (3,0,2)],
            "Unexpected state, ammo or carrier in the pictures")
    require(int(plates[0][1]) < -800 and int(plates[5][1]) >= 580, "Escort never reached the pump")
    mixes = numbers(pilot, "mix", MIX)
    require(len(mixes) == 1, "Missing or duplicate mixer record")
    mask, samples = mixes[0]
    required = sum(1 << i for i in (1, 2, 3, 5, 8, 14, 17))
    require(mask == required and samples > 4096, "Missing footsteps, cargo, shot, warning or pump")
    return {"route": "escort", "runners": ids, "motor": states, "contacts": sequence,
            "frames": [name+".png" for name in names], "screen": size,
            "sound": {"event_mask": mask, "powered_samples": samples, "muted": True},
            "simulation_requested": SIMULATION if impaired else {},
            "input": "porter uses lift, walk and fit while the escort moves, aims and fires"}
