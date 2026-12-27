"""Verify what reached each player in a fresh crossing."""
from __future__ import annotations

import json
from pathlib import Path
import re
import subprocess as sp
import uuid

import build_info
import pad
import walk
import workshop
from check import rules
from dev import ROOT, REVISION, start_editor
from history import ORDER, RELEASE, STATE, host_events
from drivers import VIEW, SIMULATION, check_pad, crew, require, verify_processes

SERVER = re.compile(r"WL crossing seq=(\d+) kind=(\d+) source=(-?\d+) struck=(-?\d+) "
                    r"from=(-?\d+),(-?\d+) to=(-?\d+),(-?\d+) surface=(\d+) cover=(\d+) remaining=(\d+)$")
SEEN = re.compile(r"WL seen seq=(\d+) kind=(\d+) source=(-?\d+) surface=(\d+) cover=(\d+)$")
PLATE = re.compile(r"WL plate name=(\w+) x=(-?\d+) y=(-?\d+) ammo=(\d+) remaining=(\d+) rev=(\d+)$")
POINTER = re.compile(r"WL pointer px=(\d+) py=(\d+) width=(\d+) height=(\d+)$")
KIT = re.compile(r"WL kit player=(\d+) rounds=(\d+) loading=(\d) shaken=(\d)$")
WATCH = re.compile(r"WL watch remaining=(\d) traveler=(-?\d+)$")
OBSERVE = re.compile(r"WL observe self=(\d+) remaining=(\d) traveler=(-?\d+)$")
MIX = re.compile(r"WL mix events=(\d+) powered=(\d+) muted=1$")

# What the player must see in the plate at the time of each action.
START = [("arrival", 5, 2, 0), ("loaded", 5, 2, 1)]
WEST = START + [(name, 5, 2, 1) for name in ("break", "shelter", "west", "rejoin")] + [("flow", 5, 0, 2)]
DIRECT = START + [
    ("lock", 5, 2, 1), ("stagger", 5, 2, 2), ("sandbags", 4, 2, 2),
    ("interrupt", 3, 1, 2), ("retreat", 2, 0, 2), ("timber", 1, 0, 2),
    ("wide", 0, 0, 2), ("empty", 0, 0, 2), ("reload", 0, 0, 2), ("flow", 5, 0, 4)
]


def events(rows, name, pattern):
    for line in rows:
        if f"WL {name} " in line:
            match = pattern.search(line)
            require(match is not None, f"Malformed {name} record")
            yield match.groups()


def numbers(rows, name, pattern):
    return [tuple(map(int, row)) for row in events(rows, name, pattern)]


def verify_plates(rows, west):
    records = list(events(rows, "plate", PLATE))
    expected = WEST if west else DIRECT
    require([(name, int(a), int(r), int(v)) for name, _, _, a, r, v in records] == expected,
            "Missing or inconsistent scene, ammunition, opponent or motor state")
    sites = {name: (int(x), int(y)) for name, x, y, *_ in records}
    if west:
        x, y = sites["shelter"]
        require(-260 < x < -185 and -570 < y < -490 and sites["west"][1] < -490,
                "Courier did not take the sheltered lane")
        require(sites["rejoin"][0] > 800, "Courier did not return above the obstacle")
    else:
        require(-500 < sites["stagger"][0] < -315, "Hit occurred outside the exposed lane")
    return [name + ".png" for name in sites]


def verify_contacts(rows, actor, west):
    # Sequence and actor matter. A visible hit on the wrong runner is a failure.
    ready, shot, empty, reload = 6, 5, 4, 3
    steel, silt, coat, wood = 1, 2, 3, 5
    warning = (ready, -1, -1, 0, 0, 2)
    if west:
        expected = [warning, (shot, -1, -1, steel, 1, 2), warning, warning, (shot, -1, -1, silt, 0, 2)]
    else:
        expected = [
            warning, (shot, -1, actor, coat, 0, 2), (shot, actor, -1, silt, 1, 2), warning,
            (shot, actor, -1, coat, 0, 1), (shot, actor, -1, coat, 0, 0),
            (shot, actor, -1, wood, 1, 0), (shot, actor, -1, silt, 0, 0),
            (empty, actor, -1, 0, 0, 0), (reload, actor, -1, 0, 0, 0)
        ]
    shots = [r for r in rows if "WL crossing " in r and "WL crossing complete " not in r]
    received = numbers(shots, "crossing", SERVER)
    require(len(received) == len(expected), "Wrong number of crossing events")
    transcript = []
    for i, (seq, kind, who, hit, x, y, tx, ty, surface, cover, left) in enumerate(received, 1):
        require(seq == i and (kind, who, hit, surface, cover, left) == expected[i-1],
                f"Wrong shot, block, hit or response at event {i}")
        if who == -1:
            require((x, y) == (250, 142), "Unexpected lookout position")
        if who == actor and surface == coat:
            require((tx, ty) == (250, 142), "A hit missed the lookout")
        if who == actor and kind == shot:
            require((x, y) == received[1][6:8], "Courier moved during the stationary test")
        transcript.append((seq, kind, who, surface, cover))
    return transcript


def verify_views(rows, expected):
    require(numbers(rows, "seen", SEEN) == expected, "Missing, duplicate or altered shot on a client")


def motor(host, west):
    states = list(events(host, "state", STATE))
    history = [(int(r), int(p), why) for r, p, _, _, _, why in states]
    held = [(0, 0, "start"), (1, 1, "order")]
    wanted = [(2, 2, "order")] if west else [(2, 0, "release"), (3, 1, "order"), (4, 2, "order")]
    require(history == held + wanted, f"Unexpected motor history {history}")
    actor = int(states[1][2])
    require(actor >= 0 and all(int(row[2]) == (actor if int(row[1]) else -1) for row in states),
            "Wrong motor owner")
    orders = numbers(host, "order", ORDER)
    check_pad(orders[:1])
    wanted = [(0, 0), (2, 1)] if west else [(0, 0), (0, 2), (2, 3)]
    require([(who, act, rev, result) for who, act, rev, _, _, result in orders] ==
            [(actor, act, rev, 0) for act, rev in wanted], "Unexpected delivery commands")
    drops = numbers(host, "release", RELEASE)
    require(drops == ([] if west else [(actor, int(states[2][3]), int(states[2][4]))]),
            "Missing or unexpected loss of cargo")
    if not west:
        require(-500 < drops[0][1] < -315, "Drop outside the exposed section")
    return actor, [row[:5] for row in states]


def verify_controls(rows, west, size):
    keys = [("+" if state == "down" else "-") + k for k, state in events(rows, "key", walk.KEY)]
    click = ["+LeftMouseButton", "-LeftMouseButton"]
    start = ["+E", "-E"] + click + ["+W"]
    path = (["+LeftShift", "+A", "-W", "-A", "+W", "-W", "+D", "-D", "-LeftShift"] if west else
            ["-W"] + click * 6 + ["+R", "-R", "+E", "-E", "+W", "-W"])
    require(keys == start + path + ["+E", "-E"], "Incorrect input pattern")
    positions = numbers(rows, "pointer", POINTER)
    require(len(positions) == (1 if west else 7) and
            all((w, h) == size and 0 <= x < w and 0 <= y < h for x, y, w, h in positions),
            "Aim point outside the camera or missing click")
    require(numbers(rows, "hint", re.compile(r"WL hint kind=(\d+)$")) == [(1,)], "Missing hands-full hint")
    require(numbers(rows, "reply", walk.REPLY) == [(0,)] * (2 if west else 3), "Unexpected pickup response")


def verify_sound(rows, west):
    mixes = numbers(rows, "mix", MIX)
    require(len(mixes) == 1, "Missing mix or duplicate report")
    mask, samples = mixes[0]
    # Sensor bits 0 through 5 belong to footsteps, handling and pump. 8 through 18 are crossing takes.
    expected = (2, 3, 5, 8, 12, 13, 17) if west else (2, 3, 4, 5, 8, 11, 13, 14, 16, 17, 18)
    require(mask & ~2 == sum(1 << i for i in expected) and samples > 4096,
            f"Missing or unexpected audible event or short pump playback {mask}, {samples}")
    return {"event_mask": mask, "powered_samples": samples, "muted": True}


def verify(lines, route, size, impaired=False):
    west = route == "west"
    network = route == "advance"
    clients = ("pilot", "mate") if network else ("pilot",)
    require(set(lines) == ({"host", *clients} if network else {"pilot"}), "Unexpected or missing process")
    verify_processes(lines, impaired)
    pilot = lines["pilot"]
    host = lines["host"] if network else pilot
    actor, states = motor(host, west)
    sequence = verify_contacts(host, actor, west)
    kit = numbers(host, "kit", KIT)
    actions = [(5, 0, 1)] + [(n, 0, 0) for n in range(4, -1, -1)] + [(0, 1, 0), (5, 0, 0)]
    require(kit == ([] if west else [(actor, *v) for v in actions]), "Unexpected stun, ammo or reload")
    if west:
        warnings = [(2, -1)] + [(2, actor), (2, -1)] * 3 + [(0, -1)]
    else:
        warnings = [(2, -1), (2, actor), (2, -1), (2, actor), (1, -1), (0, -1)]
    require(numbers(host, "watch", WATCH) == warnings, "Lookout did not commit, interrupt or withdraw")
    actors = {}
    for who in clients:
        view = list(events(lines[who], "view", VIEW))
        require([entry[1:] for entry in view] == states, f"Missing or torn motor state on {who}")
        identity = int(view[0][0])
        require(identity >= 0 and identity not in actors.values() and all(int(v[0]) == identity for v in view),
                "Missing, shared or changing identity")
        actors[who] = identity
        verify_views(lines[who], sequence)
        observed = numbers(lines[who], "observe", OBSERVE)
        require(observed == [(identity, *v) for v in warnings], f"Wrong warnings or lookout state on {who}")
    require(actors["pilot"] == actor, "Wrong person delivered the motor")
    verify_controls(pilot, west, size)
    require([r.split("WL crossing complete ")[-1] for r in pilot if "WL crossing complete " in r] ==
            [f"path={route}"], "Drive ended early or on the wrong approach")
    return {"route": route, "runners": actors, "motor": states, "contacts": sequence,
            "frames": verify_plates(pilot, west), "sound": verify_sound(pilot, west),
            "screen": size, "simulation_requested": SIMULATION if impaired else {},
            "input": "simulated controller keys and projected pointer"}


def exercise(ue: Path, env: dict[str, str], route: str, frames: str, port: int, impaired: bool, pace=None, visit=None,
             haul=None, book=None, repeat=False, alternate=False):
    build = build_info.verified(ROOT, ue, REVISION)
    candidate = workshop.verify()
    bank = workshop.verify_lock(candidate["layout"])
    folder = ROOT / "Saved" / "Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Crossing proof:", folder, flush=True)
    if alternate:
        pad.alternate_layout(folder)
    size = walk.SIZES[frames]
    log = folder / "pilot.log"
    test = {"reserve": 1, "recount": 2}.get(visit)
    if test:
        (folder / "ward").mkdir()
    study = {"spill": 1, "shield": 2, "detour": 3}.get(haul)
    if study:
        import home
        cargo = workshop.verify_cargo()
        (folder / "home").mkdir()
        if route != "advance":
            book = (book or uuid.uuid4().hex).upper()
            print("Test locker", book, flush=True)
            before = home.load(ROOT, book)
        else:
            before = []
    if route in ("advance", "escort"):
        with crew(ue, env, port, folder, impaired, sluice=True, home=bool(study)) as game:
            if route == "advance":
                game.launch("mate", "witness")
                game.until("observer arrival", lambda: game.has("mate", " rev=0 "))
                game.launch("pilot", "advance", size, visit=test, haul=study)
                game.until("delivered and recorded", lambda: game.has("pilot", "WL crossing complete path=advance")
                           and game.has("mate", " rev=4 ") and
                           (not test or game.has("mate", "WL viewed step=8 ")))
            else:
                game.launch("pilot", "escort", size)
                game.until("first courier ready", lambda: game.has("pilot", "WL plate name=arrival "))
                game.launch("mate", "porter")
                game.until("two active couriers", lambda: game.has("pilot", "WL crossing complete path=escort")
                           and game.has("mate", "WL porter complete "))
            game.finish("pilot")
            lines = game.captured
    else:
        command = start_editor(ue, "solo", port, False, log, route, size, sluice=True, pace=pace)
        if study:
            if repeat:
                command.extend(["-WLRepeat", "-WLObserve"])
            command.extend(["-WLHome", "-WLHaul=" + str(study), "-WLBook=" + book])
        if test:
            command.append("-WLVisit=" + str(test))
        command.remove("-nosound")
        command += ["-WLCheckMix", "-UseFixedTimeStep", "-FixedSeed", "-FPS=30", "-DeterministicAudio"]
        with (folder / "pilot.stdout").open("xb") as out:
            sp.run(command, cwd=ROOT, env=env, stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
                   check=True, timeout=600, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
        lines = {}
    pilot = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    device = {}
    pad.verify(pilot, device, alternate)
    lines["pilot"] = pilot
    if study:
        if repeat:
            continuation, pilot = home.new_trip(pilot, book, folder, size, build["inputs"])
            lines["pilot"] = pilot
        delivery, pilot = home.check(lines, study, folder, size, before, None if repeat else book)
        if repeat:
            delivery.update(book=book, departure=continuation)
        lines["pilot"] = pilot
    if test:
        import ward
        report, pilot = ward.check(lines, test, folder, size)
        lines["pilot"] = pilot
    if route == "rush":
        from pace import verify_rush
        proof = verify_rush(pilot, size, pace)
    elif route == "escort":
        from escort import verify_escort
        proof = verify_escort(lines, size, impaired)
        if "pad" in device:
            proof["team_pad"] = {"mate": pad.readings(lines["mate"])}
    else:
        proof = verify(lines, route, size, impaired)
    workshop.confirm(ROOT, candidate, pilot)
    loaded = "WL sluice bytes={bytes} clips={takes}".format(**bank)
    require([r[r.index("WL sluice "):] for r in pilot if "WL sluice " in r] == [loaded],
            "Unexpected or missing crossing art and sound")
    require(workshop.verify_lock(candidate["layout"]) == bank, "Crossing kit changed during play")
    if study:
        require(workshop.verify_cargo() == cargo, "Cargo changed during play")
        delivery["cargo"] = cargo
        proof["home"] = delivery
    if test:
        proof["ward"] = report
    names = walk.check_frames(folder, size, proof["frames"])
    proof["frames"] = {name: build_info.digest(folder / name) for name in names}
    proof["sound"]["take"] = walk.save_take(folder, pilot)
    trace = folder / "history.txt"
    host = [row for row in lines.get("host", pilot) if re.search(r"WL (state|order|release) ", row)]
    trace.write_text("\n".join(host_events(host)) + "\n", encoding="utf-8")
    proof["replayed"] = rules(False, trace, tests=False)
    proof.update(device)
    require(build == build_info.verified(ROOT, ue, REVISION), "Build changed during play")
    proof.update(commit=sp.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                 build=build, workshop=candidate, bank=bank)
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS crossing", route, proof["runners"], len(names), "frames", len(proof["contacts"]), "events")
