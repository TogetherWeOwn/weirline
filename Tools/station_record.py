"""Recompute the observed outcomes from both sets of actions in their original order."""
from itertools import zip_longest
import re
import subprocess as sp

from history import ORDER, STATE, RELEASE

FIELDS = (r"rev=(\d+) stage=(\d+) patient=(\d+) tow=(-?\d+) x=(-?\d+) y=(-?\d+) "
          r"open=([01]) up=([01]) pack=(\d+) holder=(-?\d+) bx=(-?\d+) by=(-?\d+) action=(\d+)$")
STATION = re.compile("WL station " + FIELDS)
ASSIST = re.compile(r"WL assist player=(\d+) intent=(\d+) seen=(\d+) x=(-?\d+) y=(-?\d+) result=(\d+)$")
LINE = re.compile(r"WL letgo player=(\d+) x=(-?\d+) y=(-?\d+)$")
BEGIN = re.compile(r"WL exercise patient=(\d+) station=(aid|protected|contested)$")
KINDS = {"exercise": ("B", BEGIN), "assist": ("A", ASSIST), "station": ("I", STATION), "letgo": ("D",LINE),
         "order": ("O", ORDER), "state": ("S", STATE), "release": ("R", RELEASE)}


def host_records(lines):
    for line in lines:
        _, separator, record = line.partition("WL ")
        if separator and record.partition(" ")[0] in KINDS:
            yield separator + record.strip()


def replay_station(exe, lines, env):
    commands, expected = [], []
    for line in lines:
        name = line.split(" ", 2)
        if len(name) < 3 or name[0] != "WL" or name[1] not in KINDS:
            raise ValueError("Invalid host record")
        op, pattern = KINDS[name[1]]
        event = pattern.fullmatch(line.strip())
        if not event:
            raise ValueError(f"Incomplete {name[1]} record")
        values = event.groups()
        if op in ("S", "I"):
            expected.append(op + " " + " ".join(values))
        elif op in ("A", "O"):
            commands.append(op + " " + " ".join(values[:-1]))
            expected.append(op + " " + values[-1])
        else:
            commands.append(op + " " + " ".join(values))
            if op != "B":
                expected.append(op)
    if len(commands) < 2 or not commands[0].startswith("B "):
        raise ValueError("No incident or no actions")
    result = sp.run([exe], cwd=exe.parent, env=env, input="\n".join(commands)+"\n",
                    text=True, capture_output=True, timeout=30)
    if result.returncode:
        raise ValueError(f"Incident stream rejected with exit {result.returncode}")
    for i, (actual, computed) in enumerate(zip_longest(expected, result.stdout.splitlines()), 1):
        if actual != computed:
            raise ValueError(f"Incident event {i} differs. Log {actual}, replay {computed}")
    print(f"PASS replayed {len(commands)-1} incident and motor requests against {len(expected)} events")
    return len(commands)-1
