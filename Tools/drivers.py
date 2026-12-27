"""One loopback process group per exercise. Read events as they reach stdout."""
from __future__ import annotations

from contextlib import contextmanager
from pathlib import Path
import queue
import re
import socket
import subprocess as sp
import threading
import time
from typing import Callable, NamedTuple

from dev import ROOT, start_editor

VIEW = re.compile(r"WL view self=(-?\d+) rev=(\d+) phase=(\d+) player=(-?\d+) x=(-?\d+) y=(-?\d+)")
FATAL = re.compile(
    r"Fatal error:|Assertion failed:|Ensure condition failed|LowLevelFatalError"
    r"|\bLog\w+: Error:|FNetGUIDCache::SupportsObject:.*WeirlineYard.*NOT Supported"
)
SIMULATION = {"PktLag": 65, "PktLoss": 2}
SETTING = re.compile(r"\b(PktLag|PktLoss) set to (\d+)\b")


def require(ok, why):
    if not ok:
        raise RuntimeError(why)


def check_pad(claims):
    pads = {(x, y) for x in (-1042, -858) for y in (-92, 92)}
    positions = {(int(order[3]), int(order[4])) for order in claims}
    require(positions <= pads and len(positions) == len(claims), "Unexpected or shared loading pad position")


def verify_processes(lines, impaired):
    for name in lines:
        require(not any(FATAL.search(row) for row in lines[name]), f"Runtime fault in {name}")
        reported = {(key, int(value)) for row in lines[name] for key, value in SETTING.findall(row)}
        if impaired:
            require(reported == set(SIMULATION.items()), f"{name} did not confirm the requested delay and loss")
        else:
            require(not any(value for _, value in reported), f"Unexpected network simulation for {name}")


class Session(NamedTuple):
    launch: Callable
    until: Callable
    has: Callable
    stop: Callable
    finish: Callable
    captured: dict[str, list[str]]


@contextmanager
def crew(ue: Path, env: dict[str, str], port: int, folder: Path, impaired: bool, *, sluice=False, station=None, home=False):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", port))
    events = queue.Queue()
    children = {}
    captured = {}
    stopped = set()
    print("Network proof:", folder, flush=True)

    def drain(name, process):
        with process.stdout as stream, (folder / f"{name}.stdout").open("wb") as file:
            for data in stream:
                file.write(data)
                row = data.decode("utf-8", errors="replace").strip()
                if "WL " in row or "listening on port" in row or FATAL.search(row) or SETTING.search(row):
                    events.put((name, row))
        events.put((name, None))

    def launch(name, role=None, size=None, *, visit=None, haul=None):
        require(name not in children, "Duplicate process name")
        command = start_editor(ue, "host" if name == "host" else "join", port, False,
                               folder / (name + ".log"), role, size, sluice=sluice, station=station)
        if home and name == "host":
            command.append("-WLHome")
        if haul:
            command.append("-WLHaul=" + str(haul))
        if visit:
            command.append("-WLVisit=" + str(visit))
        if size:
            command.remove("-nosound")
            command += ["-WLCheckMix"]
        command += ["-stdout", "-FullStdOutLogOutput", "-ExecCmds=t.MaxFPS 30"]
        if impaired:
            command.extend(f"-{k}={v}" for k, v in SIMULATION.items())
        process = sp.Popen(command, cwd=ROOT, env=env, stdin=sp.DEVNULL,
                           stdout=sp.PIPE, stderr=sp.STDOUT, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
        children[name] = process
        captured[name] = []
        threading.Thread(target=drain, args=(name, process), daemon=True).start()

    def finish(name):
        child = children[name]
        require(child.wait(timeout=45) == 0, f"{name} exited with code {child.returncode}")
        stopped.add(name)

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
        yield Session(launch, until, has, stop, finish, captured)
    finally:
        for name in reversed(children):
            if name not in stopped:
                stop(name)
