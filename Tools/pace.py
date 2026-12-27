"""Measure equal-speed load trials from the actual runner, cargo and warning stream."""
from __future__ import annotations

import re
from typing import NamedTuple

from drivers import VIEW, require, verify_processes
from trial import (KIT, MIX, OBSERVE, PLATE, SERVER, WATCH, events, motor, numbers, verify_views)
import walk

STRIDE = re.compile(r"WL stride time=(\d+) x=(-?\d+) y=(-?\d+) speed=(\d+) wind=(\d+) "
                    r"locked=([01]) shift=([01]) rate=(\d+)$")


class Sample(NamedTuple):
    ms: int
    x: int
    y: int
    speed: int
    wind: int
    locked: int
    shift: int
    rate: int


def verify_stride(samples: list[Sample], pace: str):
    short = pace == "short"
    require(pace in ("full", "short") and len(samples) > 125, "Inadequate sprint record")
    first, last = samples[0], samples[-1]
    require(first.ms == 33 and first.wind == 100 and first.shift and not first.locked, "Sprinting spent energy at rest")
    require(-1050 <= first.x <= -1030 and 825 <= last.x < 845, "Wrong start or finish line")
    require(all(b.ms - a.ms in (33, 34) and 0 <= b.x - a.x <= 19 for a, b in zip(samples, samples[1:])),
            "Missed a gait sample, reversed course or jumped forward")
    require(all(s.rate == (3 if short else 2) and s.y == -92 and 0 <= s.wind <= 100 and s.speed <= 540
                for s in samples), "Pace, load meter, speed or lane changed")
    require(all(s.shift == int(s.ms < 2510 or s.ms > 4160) for s in samples if
                not 2450 <= s.ms <= 2540 and not 4100 <= s.ms <= 4200), "Wrong shift timing")
    require(all(s.speed == 540 for s in samples if 440 < s.ms < 1650), "First sprint speed changed")
    require(all(s.speed == (300 if short else 540) for s in samples if 1950 <= s.ms <= 2450),
            "Time under load did not change")
    require(all(s.speed == 300 for s in samples if 2750 < s.ms <= 4100), "Walking speed changed")
    require(last.speed == 540 and not last.locked and last.shift, "Second sprint never reached full speed")
    locked = [s for s in samples if s.locked]
    if short:
        require(locked and 1690 <= locked[0].ms <= 1820 and locked[0].wind == 0,
                "Loaded sprint did not empty at the expected time")
        require(3130 <= locked[-1].ms < 3310 and all(
                    b.ms-a.ms in (33, 34) for a,b in zip(locked, locked[1:])),
                "Inconsistent recovery or automatic sprint")
    else:
        require(not locked and min(s.wind for s in samples) >= 45, "Unexpected exhaustion")
    coast = next(s for s in samples if s.ms >= 2850)
    refill = next(s for s in samples if s.ms >= 4070)
    require(24 <= refill.wind - coast.wind <= 30, "No recovery while walking")
    return {"start_cm": first.x, "end_cm": last.x, "finish_ms": last.ms,
            "exhausted_ms": locked[0].ms if locked else None,
            "refill_percent": refill.wind, "samples": samples}


def verify_rush(rows, size, pace):
    verify_processes({"pilot": rows}, False)
    actor, states = motor(rows, True)
    keys = [("+" if state == "down" else "-") + k for k, state in events(rows, "key", walk.KEY)]
    require(keys == ["+E", "-E", "+LeftShift", "+W", "-LeftShift", "+LeftShift", "-W", "-LeftShift", "+E", "-E"],
            "Unexpected pace controls")
    require(numbers(rows, "reply", walk.REPLY) == [(0,), (0,)] and not numbers(rows, "kit", KIT),
            "Unexpected handoff, injury or ammunition change")
    require(list(events(rows, "view", VIEW)) == [(str(actor), *s) for s in states], "Missing cargo view")
    require([row.split("WL crossing complete ")[1] for row in rows if "WL crossing complete " in row] ==
            ["path=rush"], "Run ended early")
    trace = verify_stride([Sample(*row) for row in numbers(rows, "stride", STRIDE)], pace)
    plates = list(events(rows, "plate", PLATE))
    names = ["arrival", "loaded", "stride", "reserve", "walking", "finish", "flow"]
    require([p[0] for p in plates] == names and [int(p[5]) for p in plates] == [0,1,1,1,1,1,2] and
            [int(p[4]) for p in plates] == [2]*6+[0] and all(p[3] == '5' for p in plates),
            "Lost a state or spent ammunition")
    warnings = numbers(rows, "watch", WATCH)
    require(warnings and warnings[0] == (2, -1) and (2, actor) in warnings and warnings[-1] == (0, -1),
            "No lookout or no withdrawal")
    require(numbers(rows, "observe", OBSERVE) == [(actor, *r) for r in warnings], "Warning was not visible")
    fired = [r for r in rows if "WL crossing complete" not in r]
    contacts = []
    for i, (seq, k, who, hit, x, y, tx, ty, surface, cover, left) in enumerate(numbers(fired, "crossing", SERVER), 1):
        require(seq == i and k in (5, 6) and (who, hit, x, y, left) == (-1,-1,250,142,2) and
                ((k == 6 and not surface and not cover) or (k == 5 and surface in (1,2,4,5))),
                "Inconsistent return fire or an unexpected hit")
        contacts.append((seq, k, who, surface, cover))
    require(any(c[1] == 5 for c in contacts), "No return fire")
    verify_views(rows, contacts)
    mixes = numbers(rows, "mix", MIX)
    require(len(mixes) == 1, "Missing or duplicate mixer evidence")
    mask, samples = mixes[0]
    required = 44 | 1 << 8 | 1 << 17
    for _, k, _, surface, _ in contacts:
        if k == 5:
            required |= 1 << (11+surface)
    require(mask & ~2 == required and samples > 4096, "Unexpected or missing sound")
    return {"route": "rush", "pace": pace, "runners": {"pilot": actor}, "screen": size, "effort": trace,
            "motor": states, "contacts": contacts, "frames": [name+".png" for name in names],
            "sound": {"event_mask": mask, "powered_samples": samples, "muted": True},
            "simulation_requested": {}, "input": "simulated controller keys"}
