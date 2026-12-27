from __future__ import annotations

import json
from pathlib import Path
import subprocess as sp
import tempfile
import time

import build_info
from check import rules
from dev import ROOT, REVISION
from drivers import VIEW, SIMULATION, check_pad, crew as connect, require, verify_processes
from history import ORDER, RELEASE, STATE, host_events

OBSERVERS = ("bank", "gate")


def verify(lines: dict[str, list[str]], impaired=False, reverse=False, crew=False) -> dict:
    def parse(role, pattern):
        return [match.groups() for row in lines[role] if (match := pattern.search(row))]

    observers = OBSERVERS if crew else ()
    require(set(lines) == {"host", "left", "right", "late", *observers}, "Unexpected or missing connection")
    verify_processes(lines, impaired)
    states = parse("host", STATE)
    steps = [(int(r), int(stage), reason) for r, stage, _, _, _, reason in states]
    require(steps == [(0, 0, "start"), (1, 1, "order"), (2, 0, "release"),
                      (3, 1, "order"), (4, 2, "order")], f"Unexpected state sequence {steps}")
    views = {name: parse(name, VIEW) for name in ("left", "right", "late")}
    first, last = states[1][2], states[-1][2]
    require(first != last and states[3][2] == last, "Wrong recovery owner")
    require(states[0][2:5] == ("-1", "-950", "0") and states[2][2] == "-1",
            "A resting item cannot have an owner")
    require(states[4][3:5] == ("950", "0"), "Pump position changed")
    owners = {}
    for name in ("left", "right"):
        ids = {view[0] for view in views[name]}
        require(len(ids) == 1, f"{name} identity changed or was missing")
        owner = ids.pop()
        require(owner not in owners, "Two connections shared a player id")
        owners[owner] = name
        require(any(view[1:4] == ("1", "1", first) for view in views[name]), "Clients disagree on carrier")
    require(set(owners) == {first, last}, "Unknown connection claimed the item")
    releases = parse("host", RELEASE)
    require(len(releases) == 1 and releases[0][0] == first, "Expected one release by the departing carrier")
    require(all(int(actor) >= 0 for actor in owners), "A connection has no valid player id")
    if reverse:
        require(owners[first] == "right", "The second connection must win the reversed claim")
    survivor = owners[last]
    seen = [view[1:] for view in views[survivor] if int(view[1]) > 0]
    require(seen == [row[:5] for row in states[1:]], "Survivor missed a state or saw a torn snapshot")
    require(len(views["late"]) == 1 and views["late"][0][1:] == states[-1][:5] and
            int(views["late"][0][0]) >= 0 and views["late"][0][0] not in owners,
            "A late joiner did not start with the final state")
    identities = {int(who) for who in owners} | {int(views["late"][0][0])}
    witnesses = {}
    for name in observers:
        snapshots = parse(name, VIEW)
        require([v[1:] for v in snapshots] == [row[:5] for row in states], f"{name} missed a transfer")
        identity = int(snapshots[0][0])
        require(identity >= 0 and identity not in identities and all(int(v[0]) == identity for v in snapshots),
                f"{name} changed or shared an identity")
        identities.add(identity)
        witnesses[name] = identity
    orders = parse("host", ORDER)
    check_pad(orders[:2])
    outcomes = [(actor, act, rev, result) for actor, act, rev, _, _, result in orders]
    require(outcomes == [(first, "0", "0", "0"), (last, "0", "0", "1"),
                         (last, "0", "2", "0"), (last, "2", "3", "0"),
                         (last, "2", "3", "1")], f"Unexpected order results {outcomes}")
    require(sum("WL reply result=1" in row for row in lines[survivor]) == 2,
            "Both stale requests must be rejected on the surviving client")
    return {"winner": owners[first], "delivered_by": survivor, "crew": witnesses,
            "history": steps, "late_revision": 4, "stale_rejections": 2,
            "simulation_requested": SIMULATION if impaired else {}, "reverse": reverse}


def exercise(ue: Path, env: dict[str, str], port: int, impaired: bool, reverse: bool = False,
             crew: bool = False):
    build = build_info.verified(ROOT, ue, REVISION)
    base = ROOT / "Saved" / "Proof"
    base.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="pair-", dir=base))
    observers = OBSERVERS if crew else ()
    started = time.monotonic()
    with connect(ue, env, port, folder, impaired) as game:
        captured = game.captured
        has, until = game.has, game.until
        for name in observers:
            game.launch(name, "watch")
            until(f"{name} arrival", lambda role=name: has(role, " rev=0 "))
        game.launch("left", "second" if reverse else "contest")
        until("first claimant", lambda: has("left", " rev=0 "))
        game.launch("right", "contest")
        until("contested claim", lambda: all(has(key, " rev=1 ") for key in ("left", "right", *observers))
              and any(has(key, "WL reply result=1") for key in ("left", "right")))
        loser = "left" if has("left", "WL reply result=1") else "right"
        game.stop("right" if loser == "left" else "left")
        until("recovery, install and stale delivery",
              lambda: has(loser, " rev=4 ") and has("host", " action=2 seen=3 ") and
              sum("WL reply result=1" in row for row in captured[loser]) >= 2 and
              len([row for row in captured["host"] if "WL order " in row]) >= 5)
        game.launch("late", "watch")
        until("late connection", lambda: has("late", " rev=4 "))
        until("crew sees the pump", lambda: all(has(key, " rev=4 ") for key in observers))
        proof = verify(captured, impaired, reverse, crew)
        trace = folder / "history.txt"
        trace.write_text("\n".join(host_events(captured["host"])) + "\n", encoding="utf-8")
        proof.update(seconds=round(time.monotonic() - started, 2),
                     commit=sp.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip())
    proof["replayed"] = rules(False, trace, tests=False)
    require(build == build_info.verified(ROOT, ue, REVISION), "Build changed during play")
    proof["build"] = build
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS", proof, flush=True)
