from __future__ import annotations

import json
from pathlib import Path
import queue
import re
import socket
import subprocess as sp
import tempfile
import threading
import time

import build_info
from check import rules
from dev import ROOT, REVISION, start_editor
from history import ORDER, RELEASE, STATE, host_events

VIEW = re.compile(r"WL view self=(-?\d+) rev=(\d+) phase=(\d+) player=(-?\d+) x=(-?\d+) y=(-?\d+)")
FATAL = re.compile(
    r"Fatal error:|Assertion failed:|Ensure condition failed|LowLevelFatalError"
    r"|\bLog\w+: Error:|FNetGUIDCache::SupportsObject:.*WeirlineYard.*NOT Supported"
)
OBSERVERS = ("bank", "gate")
SIMULATION = {"PktLag": 65, "PktLoss": 2}
SETTING = re.compile(r"\b(PktLag|PktLoss) set to (\d+)\b")


def require(ok, why):
    if not ok:
        raise RuntimeError(why)


def check_pad(claims):
    pads = {(x, y) for x in (-1042, -858) for y in (-92, 92)}
    positions = {(int(order[3]), int(order[4])) for order in claims}
    require(positions <= pads and len(positions) == len(claims), "Unexpected or shared loading pad position")


def verify(lines: dict[str, list[str]], impaired=False, reverse=False, crew=False) -> dict:
    def parse(role, pattern):
        return [match.groups() for row in lines[role] if (match := pattern.search(row))]

    observers = OBSERVERS if crew else ()
    require(set(lines) == {"host", "left", "right", "late", *observers}, "Unexpected or missing connection")
    for name in lines:
        require(not any(FATAL.search(row) for row in lines[name]), f"Runtime fault in {name}")
        reported = {(key, int(value)) for key, value in parse(name, SETTING)}
        if impaired:
            require(reported == set(SIMULATION.items()), f"{name} did not confirm the requested delay and loss")
        else:
            require(not any(value for _, value in reported), f"Unexpected network simulation for {name}")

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
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", port))
    base = ROOT / "Saved" / "Proof"
    base.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="pair-", dir=base))
    observers = OBSERVERS if crew else ()
    events = queue.Queue()
    children = {}
    captured = {}
    stopped = set()
    started = time.monotonic()
    print("Network proof:", folder, flush=True)

    def drain(name, process):
        with process.stdout as stream, (folder / f"{name}.stdout").open("wb") as file:
            for data in stream:
                file.write(data)
                row = data.decode("utf-8", errors="replace").strip()
                if "WL " in row or "listening on port" in row or FATAL.search(row) or SETTING.search(row):
                    events.put((name, row))
        events.put((name, None))

    def launch(name, role=None):
        command = start_editor(ue, "host" if name == "host" else "join", port, False,
                               folder / (name + ".log"), role)
        command += ["-stdout", "-FullStdOutLogOutput", "-ExecCmds=t.MaxFPS 30"]
        if impaired:
            command.extend(f"-{k}={v}" for k, v in SIMULATION.items())
        process = sp.Popen(command, cwd=ROOT, env=env, stdin=sp.DEVNULL,
                           stdout=sp.PIPE, stderr=sp.STDOUT, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
        children[name] = process
        captured[name] = []
        threading.Thread(target=drain, args=(name, process), daemon=True).start()

    def stop(name):
        stopped.add(name)
        child = children[name]
        if child.poll() is None:
            child.terminate()
        child.wait(timeout=15)

    def until(description, predicate, budget=240):
        deadline = time.monotonic() + budget
        while not predicate():
            try:
                name, row = events.get(timeout=max(0, deadline - time.monotonic()))
            except queue.Empty:
                raise RuntimeError(f"Timed out waiting for {description}. Logs in {folder}") from None
            if row is None:
                require(name in stopped, f"{name} exited before {description}. Logs in {folder}")
                continue
            require(not FATAL.search(row), f"Runtime fault in {name}. Logs in {folder}")
            captured[name].append(row)
            if "WL " in row:
                print(name, row[row.index("WL "):], flush=True)

    def has(name, text):
        return any(text in row for row in captured[name])

    try:
        launch("host")
        until("server readiness", lambda: has("host", f"listening on port {port}") and
              has("host", "WL state rev=0 "), 420)
        for name in observers:
            launch(name, "watch")
            until(f"{name} arrival", lambda role=name: has(role, " rev=0 "))
        launch("left", "second" if reverse else "contest")
        until("first claimant", lambda: has("left", " rev=0 "))
        launch("right", "contest")
        until("contested claim", lambda: all(has(key, " rev=1 ") for key in ("left", "right", *observers))
              and any(has(key, "WL reply result=1") for key in ("left", "right")))
        loser = "left" if has("left", "WL reply result=1") else "right"
        stop("right" if loser == "left" else "left")
        until("recovery, install and stale delivery",
              lambda: has(loser, " rev=4 ") and has("host", " action=2 seen=3 ") and
              sum("WL reply result=1" in row for row in captured[loser]) >= 2 and
              len([row for row in captured["host"] if "WL order " in row]) >= 5)
        launch("late", "watch")
        until("late connection", lambda: has("late", " rev=4 "))
        until("crew sees the pump", lambda: all(has(key, " rev=4 ") for key in observers))
        proof = verify(captured, impaired, reverse, crew)
        trace = folder / "history.txt"
        trace.write_text("\n".join(host_events(captured["host"])) + "\n", encoding="utf-8")
        proof.update(seconds=round(time.monotonic() - started, 2),
                     commit=sp.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip())
    finally:
        for name in reversed(children):
            if name not in stopped:
                stop(name)
    proof["replayed"] = rules(False, trace, tests=False)
    require(build == build_info.verified(ROOT, ue, REVISION), "Build changed during play")
    proof["build"] = build
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS", proof, flush=True)
