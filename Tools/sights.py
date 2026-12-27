"""Check both zoom levels through the controller input path in a local yard."""
import argparse
import json
import math
import re
import subprocess as sp
import uuid

import build_info
import dev
import pad
import walk
import workshop
from drivers import require, verify_processes

SIGHT = re.compile(r'WL sight id=(\d+) start=([-\d.]+),([-\d.]+) end=([-\d.]+),([-\d.]+)$')
BARREL = re.compile(r'WL barrel id=(\d+) angle=(\d+) px=([-\d.]+) py=([-\d.]+)$')


def geometry(size, sights, barrels, shots):
    width, height = size
    require(len(sights) == len(barrels) == len(shots) == 16, 'Expected eight directions twice')
    frames = []
    for i, (sight, barrel, shot) in enumerate(zip(sights, barrels, shots)):
        index, x, y, end_x, end_y = map(float, sight)
        step, angle, tip_x, tip_y = map(float, barrel)
        heading = 45 * (i % 8)
        require(i == index == step and heading == angle, 'Wrong frame or heading')
        require(0 < tip_x < width and 0 < tip_y < height, 'Gun is out of frame')
        radians = math.radians(heading)
        north, east = math.cos(radians), math.sin(radians)
        require(tuple(shot) == (round(1000 * north), round(1000 * east)), 'Shot left the stick bearing')
        scale = width * 1000 / (2500 if i < 8 else 1300)
        dx, dy = east, -north * .715
        require(math.dist((end_x - x, end_y - y), (scale * dx, scale * dy)) < 1,
                'Wrong screen direction or camera width')
        offset = min(size) * .155 / math.hypot(dx, dy)
        center = [x + dx * offset, y + dy * offset]
        require(10 < center[0] < width - 10 and 10 < center[1] < height - 10, 'Sight is out of frame')
        frames.append(dict(index=i, angle=heading, center=center, muzzle=[tip_x, tip_y]))
    return frames


def check(rows, folder, size, alternate):
    verify_processes({'pilot': rows}, False)
    inputs = pad.readings(rows, alternate)
    reloads = [line.rsplit('state=', 1)[-1] for line in rows if 'WL key name=R state=' in line]
    require(reloads == ['down', 'up'] * 3, 'Expected one reload press per empty magazine')
    require(inputs['buttons'].get('DPad_Up') == 20, 'Expected ten distinct zoom presses and releases')
    require(sum(line.endswith('WL barrel end shots=16') for line in rows) == 1, 'Incomplete drive')
    for line in rows:
        require('WL missing shot window' not in line and 'WL aim failed' not in line, 'Missed aim or flash')

    def collect(tag, pattern):
        values = []
        for line in rows:
            if tag in line:
                hit = pattern.search(line)
                require(hit is not None, 'Invalid ' + tag)
                values.append(hit.groups())
        return values

    frames = geometry(size, collect('WL sight ', SIGHT), collect('WL barrel id=', BARREL), inputs['shots'])
    files = [f'{prefix}-{i:02}.png' for i in range(16) for prefix in ('before', 'flash')]
    walk.check_frames(folder, size, files)
    return dict(angles=frames, screen=size, alternate=alternate, pad=inputs,
                frames={name: build_info.digest(folder / name) for name in files})


def exercise(size, alternate):
    root, ue = dev.ROOT, dev.engine_root()
    build = build_info.verified(root, ue, dev.REVISION)
    require(not (root / "Local/Study/Service.txt").exists()
            and not (root / "Saved/Playtests/Invite.txt").exists(), "Use a local development checkout")
    kit = workshop.verify()
    folder = root / "Saved/Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Sights proof", folder, flush=True)
    if alternate:
        pad.alternate_layout(folder)
    log = folder / "pilot.log"
    command = dev.start_editor(ue, "solo", 17995, False, log, "barrels", size, sluice=True)
    if "-WLPadTest" not in command:
        command += ["-WLPadTest", "-WLController"]
    with (folder / "pilot.stdout").open("xb") as out:
        sp.run(command, cwd=root, env=dev.build_env(3), stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
               check=True, timeout=160, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
    rows = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    workshop.confirm(root, kit, rows)
    proof = check(rows, folder, size, alternate)
    require(build == build_info.verified(root, ue, dev.REVISION), "Build changed during play")
    proof['build'] = build['inputs']
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS stick bearings, trigger pulls and zoom", size, "alternate" if alternate else "standard")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--small", action="store_true", help="Run at 800 by 600")
    parser.add_argument("--alternate", action="store_true", help="Swap sticks, change buttons and invert aim")
    args = parser.parse_args()
    exercise((800, 600) if args.small else (1280, 800), args.alternate)
