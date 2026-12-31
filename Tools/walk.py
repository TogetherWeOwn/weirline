from __future__ import annotations

from array import array
import json
from pathlib import Path
import re
import struct
import subprocess as sp
import sys
import time
import uuid
import wave

import build_info
import workshop
from check import rules
from dev import ROOT, REVISION, start_editor
from history import ORDER, STATE, host_events
from drivers import FATAL, VIEW, check_pad, require

SIZES = {"standard": (1280, 800), "narrow": (800, 600)}
KEY = re.compile(r"WL key name=(\w+) state=(down|up)")
REPLY = re.compile(r"WL reply result=(\d+)")


def verify_inputs(rows):
    sequence = []
    for row in rows:
        if key := KEY.search(row):
            sequence.append(("+" if key[2] == "down" else "-") + key[1].lower())
        elif order := ORDER.search(row):
            sequence.append("act" + order[2])
    expected = ["+e", "act0", "-e", "+leftshift", "+w", "-w", "-leftshift",
                "+e", "act2", "-e", "+q", "act1", "-q", "+e", "act0", "-e",
                "+w", "-w", "+e", "act2", "-e"]
    require(sequence == expected, f"Unexpected controls and actions {sequence}")


def verify(rows, control):
    def events(pattern):
        return [m.groups() for row in rows if (m := pattern.search(row))]

    require(not any(FATAL.search(row) for row in rows), "Runtime fault during the solo walk")
    verify_inputs(rows)
    require(events(REPLY) == [("0",), ("2",), ("0",), ("0",), ("0",)],
            "Unexpected feedback on solo actions")
    states = events(STATE)
    require([(r, p, why) for r, p, _, _, _, why in states] == [
        ("0", "0", "start"), ("1", "1", "order"), ("2", "0", "order"),
        ("3", "1", "order"), ("4", "2", "order")], "Unexpected delivery history")
    views = events(VIEW)
    actor = states[1][2]
    require(int(actor) >= 0 and views == [(actor, *row[:5]) for row in states],
            "Player missed an authoritative state")
    orders = events(ORDER)
    check_pad(orders[:1])
    require([(who, act, rev, result) for who, act, rev, _, _, result in orders] == [
        (actor, "0", "0", "0"), (actor, "2", "1", "2"), (actor, "1", "1", "0"),
        (actor, "0", "2", "0"), (actor, "2", "3", "0")], "Unexpected solo action sequence")
    require(-500 < int(states[2][3]) < -200, "The motor was not set down along the lane")
    speeds = events(re.compile(r"WL (sprint|walk) speed=(\d+)"))
    require([kind for kind, _ in speeds] == ["sprint", "walk"], "Missing speed measurement")
    sprint, walk = (int(value) for _, value in speeds)
    require(abs(walk - 300) <= 3 and abs(sprint - (540 if control else 375)) <= 3,
            f"Unexpected speeds {sprint} and {walk}")
    require(sum("WL walk complete" in row for row in rows) == 1, "Solo run did not finish")
    return {"control": control, "sprint_cm_s": sprint, "walk_cm_s": walk, "installed": 1,
            "input": "simulated controller keys"}


def images(folder, size, survey=None):
    names = [f"yard-{revision}.png" for revision in range(5)]
    if survey:
        names.extend(survey)
    return check_frames(folder, size, names)


def check_frames(folder, size, names):
    seen = set()
    for name in names:
        path = folder / name
        with path.open("rb") as stream:
            header = stream.read(24)
            require(len(header) == 24, f"Missing PNG header in {path}")
            stream.seek(-12, 2)
            require(stream.read() == bytes.fromhex("0000000049454e44ae426082"), f"Unfinished frame in {path}")
        require(header[:8] == b"\x89PNG\r\n\x1a\n" and header[12:16] == b"IHDR" and
                struct.unpack(">II", header[16:24]) == size, f"Unexpected frame dimensions in {path}")
        digest = build_info.digest(path)
        require(digest not in seen, f"Reused image in {path}")
        seen.add(digest)
    return names


def verify_survey(rows, size):
    views = {}
    angle = re.compile(r"WL look index=(\d+) loaded=(\d+) heading=(-?\d+) north=(-?\d+) "
                       r"width=(\d+) lead=(-?\d+) px=(-?\d+) py=(-?\d+)$")
    lateral = re.compile(r"WL strafe heading=(-?\d+) moving=(-?\d+) speed=(\d+) px=(-?\d+) py=(-?\d+)$")
    looks = [row for row in rows if "WL look " in row]
    passes = [row for row in rows if "WL strafe " in row]
    require(len(looks) == 16 and len(passes) == 1, "Incomplete view sweep")
    for n, line in enumerate(looks):
        match = angle.search(line)
        require(match is not None, "Invalid heading record")
        i, held, yaw, north, width, lead, x, y = map(int, match.groups())
        require(i == n and held == n // 8, "Unexpected stance or frame order")
        require(abs((yaw - 135 - n * 45 + 180) % 360 - 180) <= 2 and north == 0, "Heading or compass drifted")
        require(abs(width - (2500 if held else 2380)) <= 3 and 50 <= lead <= 65, "Zoom or camera lead failed")
        views[f"look-{n}.png"] = dict(heading=yaw % 360, width=width, lead=lead, x=x, y=y)
    match = lateral.search(passes[0])
    require(match is not None, "Invalid strafe record")
    yaw, moving, speed, x, y = map(int, match.groups())
    require(abs(yaw - 90) <= 2 and abs(moving) <= 2 and speed >= 350, "Expected northward strafe facing east")
    views["strafe.png"] = dict(heading=yaw, moving=moving, speed=speed, x=x, y=y)
    require(all(0 <= v["x"] < size[0] and 0 <= v["y"] < size[1] for v in views.values()), "Runner off screen")
    return views


def verify_mix(rows):
    reports = [r for r in rows if "WL mix " in r]
    require(len(reports) == 1, "Expected one mix check after the pump starts")
    report = re.search(r"WL mix events=(\d+) powered=(\d+) muted=1$", reports[0])
    require(report is not None, "Invalid mix report")
    events, samples = map(int, report.groups())
    require(events in (60, 62) and samples > 4096,
            "Expected loaded footsteps, pickup, drop, engagement and pump samples")
    return {"event_mask": events, "powered_samples": samples, "muted": True}


def save_take(folder: Path, rows):
    entries = [line for line in rows if "WL take " in line]
    require(len(entries) == 1, "Expected one audio capture")
    take = re.search(r"WL take frames=(\d+) rate=(\d+)$", entries[0])
    require(take is not None, "Invalid capture metadata")
    frames, rate = map(int, take.groups())
    require(16000 <= rate <= 192000 and 4 * rate <= frames <= 30 * rate, "Invalid capture length")
    source = folder / "yard.pcm"
    require(source.is_file() and source.stat().st_size == frames * 4, "Incomplete stereo capture")
    raw = source.read_bytes()
    samples = array("h", raw)
    if sys.byteorder != "little":
        samples.byteswap()
    left, right = samples[::2], samples[1::2]
    peaks = [max(abs(min(side)), abs(max(side))) for side in (left, right)]
    require(min(peaks) > 32 and max(peaks) < 32767 and left != right, "Silent, clipped or dual-mono capture")
    path = folder / "yard.wav"
    with wave.open(str(path), "wb") as file:
        file.setparams((2, 2, rate, frames, "NONE", "NONE"))
        file.writeframes(raw)
    return {"file": path.name, "sha256": build_info.digest(path), "frames": frames, "rate": rate, "peaks": peaks}


def exercise(ue: Path, env: dict[str, str], control: bool, frames: str | None, sound: bool = False,
             survey: bool = False):
    build = build_info.verified(ROOT, ue, REVISION)
    folder = ROOT / "Saved" / "Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Solo proof:", folder, flush=True)
    size = SIZES.get(frames)
    candidate = workshop.verify() if size else None
    log = folder / "walk.log"
    command = start_editor(ue, "solo", 17777, control, log, "walk", size)
    if sound:
        require(size is not None, "The sound check needs a rendered walk")
        command.remove("-nosound")
        command += ["-WLCheckMix"]
    if survey:
        require(size is not None, "Survey requires rendered frames")
        command += ["-WLSurvey"]
    command += ["-ExecCmds=t.MaxFPS 30"]
    started = time.monotonic()
    with (folder / "walk.stdout").open("xb") as out:
        sp.run(command, cwd=ROOT, env=env, stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
               check=True, timeout=1800 if size else 300, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
    rows = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    proof = verify(rows, control)
    if sound:
        proof["sound"] = verify_mix(rows)
        proof["sound"]["take"] = save_take(folder, rows)
    if survey:
        proof["survey"] = verify_survey(rows, size)
    if candidate:
        workshop.confirm(ROOT, candidate, rows)
        proof["workshop"] = candidate
    trace = folder / "history.txt"
    host = [row for row in rows if re.search(r"WL (state|order|release) ", row)]
    trace.write_text("\n".join(host_events(host)) + "\n", encoding="utf-8")
    proof.update(seconds=round(time.monotonic() - started, 2), frames=images(folder, size, proof.get("survey")) if size else [],
                 commit=sp.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip())
    proof["replayed"] = rules(False, trace, tests=False)
    require(build == build_info.verified(ROOT, ue, REVISION), "Build changed during play")
    proof["build"] = build
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS", proof)
