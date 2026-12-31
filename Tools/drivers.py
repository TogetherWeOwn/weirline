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
def crew(ue: Path, env: dict[str, str], port: int, folder: Path, impaired: bool, *,
         sluice=False, station=None, read_to_end=False):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", port))
    events = queue.Queue()
    children = {}
    readers = {}
    captured = {}
    stopped = set()
    eof = set()
    print("Network proof:", folder, flush=True)

    def drain(name, process):
        with process.stdout as stream, (folder / f"{name}.stdout").open("wb") as file:
            for data in stream:
                file.write(data)
                row = data.decode("utf-8", errors="replace").strip()
                if "WL " in row or "listening on port" in row or FATAL.search(row) or SETTING.search(row):
                    events.put((name, row))
        events.put((name, None))

    def launch(name, role=None, size=None):
        require(name not in children, "Duplicate process name")
        command = start_editor(ue, "host" if name == "host" else "join", port, False,
                               folder / (name + ".log"), role, size, sluice=sluice, station=station)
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
        reader = threading.Thread(target=drain, args=(name, process), daemon=True)
        readers[name] = reader
        reader.start()

    def finish(name):
        child = children[name]
        require(child.wait(timeout=45) == 0, f"{name} exited with code {child.returncode}")
        stopped.add(name)

    def stop(name):
        child = children[name]
        if child.poll() is None:
            child.terminate()
        try:
            child.wait(timeout=15)
        except sp.TimeoutExpired as timeout:
            try:
                child.kill()
                child.wait(timeout=15)
            except Exception as error:
                timeout.add_note(f"Could not kill and reap {name}: {error}")
            else:
                stopped.add(name)
            raise
        stopped.add(name)

    def cleanup(original=None):
        failure = original
        for name in reversed(children):
            if name in stopped:
                continue
            try:
                stop(name)
            except BaseException as error:
                if failure is None:
                    failure = error
                else:
                    failure.add_note(f"Stopping {name}: {error}")
        if original is None and failure is not None:
            raise failure

    def until(description, predicate, budget=240):
        deadline = time.monotonic() + budget
        while not predicate():
            try:
                name, row = events.get(timeout=max(0, deadline - time.monotonic()))
            except queue.Empty:
                raise RuntimeError(f"Timed out waiting for {description}. Logs in {folder}") from None
            if row is None:
                eof.add(name)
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
    except BaseException as error:
        cleanup(error)
        raise
    else:
        cleanup()
        if read_to_end:
            # Stdout can still contain evidence after the last requested snapshot.
            for name, reader in readers.items():
                reader.join(timeout=15)
                require(not reader.is_alive(), f"Timed out reading {name} stdout. Logs in {folder}")
            while not events.empty():
                name, row = events.get_nowait()
                if row is None:
                    eof.add(name)
                else:
                    captured[name].append(row)
            missing = children.keys() - eof
            require(not missing, f"Incomplete stdout for {', '.join(sorted(missing))}. Logs in {folder}")
