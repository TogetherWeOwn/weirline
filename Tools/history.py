from __future__ import annotations

from itertools import zip_longest
from pathlib import Path
import re
import subprocess as sp

STATE = re.compile(r"WL state rev=(\d+) phase=(\d+) player=(-?\d+) x=(-?\d+) y=(-?\d+) event=(\w+)")
ORDER = re.compile(r"WL order player=(-?\d+) action=(\d+) seen=(-?\d+) x=(-?\d+) y=(-?\d+) result=(\d+)")
RELEASE = re.compile(r"WL release player=(-?\d+) x=(-?\d+) y=(-?\d+)")


def host_events(lines):
    for line in lines:
        _, marker, tail = line.partition("WL ")
        if marker:
            row = marker + tail.strip()
            if not any(pattern.fullmatch(row) for pattern in (STATE, ORDER, RELEASE)):
                raise ValueError(f"Unknown or incomplete host event: {row[:96]}")
            yield row


def replay(exe: Path, lines, env):
    commands, expected = [], []
    for row in host_events(lines):
        if match := STATE.fullmatch(row):
            expected.append("S " + " ".join(match.groups()))
        elif match := ORDER.fullmatch(row):
            commands.append("O " + " ".join(match.groups()[:-1]))
            expected.append("O " + match[6])
        else:
            commands.append("R " + " ".join(RELEASE.fullmatch(row).groups()))
            expected.append("R")
    if not commands:
        raise ValueError("No host commands to replay")
    result = sp.run([exe, "--replay"], cwd=exe.parent, env=env, input="\n".join(commands) + "\n",
                    text=True, capture_output=True, timeout=30)
    if result.returncode:
        raise ValueError(f"Replay rejected the command stream, exit {result.returncode}: {result.stderr[:120]}")
    for n, (recorded, computed) in enumerate(zip_longest(expected, result.stdout.splitlines()), 1):
        if recorded != computed:
            raise ValueError(f"Event {n} differs. Log {recorded}, replay {computed}")
    print(f"PASS replayed {len(commands)} server commands against {len(expected)} events")
    return len(commands)
