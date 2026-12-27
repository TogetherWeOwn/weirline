"""Read a solo playtest, filter engine logs and locate sustained contact with the yard."""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import re
import subprocess
import uuid
from typing import NamedTuple
from archived_sites import SITES

ROOT = Path(__file__).resolve().parents[1]
LAYOUT = '44e6bf98'
OBJECTS = ('Ground', 'West edge', 'South edge', 'East edge', 'North edge',
           'Tow truck', 'Coil shed', 'Parts shelf', 'Sacks by the shed', 'Return relay',
           'Oil tank', 'Clinic feed', 'Pump face', 'West fitting', 'West pipe',
           'East fitting', 'East pipe', 'Dock crane', 'Supply crates', 'Sandbags',
           'Pressure line', 'Twin tanks', 'Pallet stack', 'Loose sacks', 'Barrels',
           'Spare tires', 'West crates', 'North freight', 'Southwest pole', 'West pole',
           'Northwest pole', 'East pole', 'Northeast pole')
ROUTES = {'crossing': (0, 1), 'home': (0, 1), 'yard': (0, 0), 'a': (2, 1), 'b': (3, 1)}


class Step(NamedTuple):
    ms: int
    north: int
    east: int
    forward: int
    right: int
    speed: int
    yaw: int
    width: int
    sprint: int
    reserve: int
    winded: int
    cargo: int
    lookout: int
    wall: int
    impact_n: int
    impact_e: int
    mark: int


BIT = (0, 1)
AXIS = (-1, 1)
CM = (-4000, 4000)
LIMITS = (
    (CM, CM, AXIS, AXIS, (0, 2000), (-360, 360), (500, 10000), BIT, (0, 100), BIT,
     (0, 2), (-1, 2), (-1, len(OBJECTS)-1), CM, CM, BIT),
    ((0, 2), CM, CM, (0, 6)),
    ((0, 7), BIT, BIT, CM, CM, CM, CM, (0, 5), BIT, (0, 2)),
    ((0, 5), BIT, BIT),
    ((0, 60000), (0, 60000), (0, 60000)),
)


def validate(record):
    keys = {'v', 'run', 'build', 'layout', 'origin', 'pace', 'watch', 'rows', 'notes', 'complete'}
    if not isinstance(record, dict) or set(record) != keys:
        raise ValueError('Unknown fields')
    if (type(record['v']) is not int or record['v'] != 1 or
            not isinstance(record['layout'], str) or record['layout'] not in (LAYOUT, *SITES) or
            not isinstance(record['run'], str) or not re.fullmatch('[0-9a-f]{32}', record['run']) or
            not isinstance(record['build'], str) or not re.fullmatch('[0-9a-f]{40}(?:[0-9a-f]{24})?', record['build']) or
            record['origin'] not in ('owner', 'script', 'guest') or
            type(record['pace']) is not int or record['pace'] not in range(4) or
            type(record['watch']) is not int or record['watch'] not in (0, 1)):
        raise ValueError('Unknown build, yard or playtest metadata')
    rows = record['rows']
    if not isinstance(rows, list) or not rows or len(rows) > 100000:
        raise ValueError('No playtest or too many events')
    last = -1
    has_steps = False
    for row in rows:
        if (not isinstance(row, list) or len(row) < 2 or not all(type(v) is int for v in row)
                or row[0] not in range(len(LIMITS)) or not max(0, last) <= row[1] <= 21600000):
            raise ValueError('Bad playtest order or row type')
        bounds = LIMITS[row[0]]
        if len(row) != len(bounds)+2 or any(not lo <= v <= hi for v, (lo, hi) in zip(row[2:], bounds)):
            raise ValueError('Unexpected playtest values')
        if row[0] == 0:
            s = Step(*row[1:])
            if s.wall == 0 or (s.wall < 0 and (s.impact_n or s.impact_e)):
                raise ValueError('Contact is inconsistent')
            has_steps = True
        last = row[1]
    if not has_steps:
        raise ValueError('No movement samples')
    if type(record['complete']) is not bool or not isinstance(record['notes'],list):
        raise ValueError('Bad completion or feedback field')
    for note in record['notes']:
        if (not isinstance(note, list) or len(note) != 4 or
                not all(type(v) is int for v in note[:3]) or not 0 <= note[0] <= 21600000 or
                not 0 <= note[1] <= 6 or not 0 <= note[2] <= 4 or
                not isinstance(note[3], str) or len(note[3].encode('utf-16-le')) > 1600 or
                re.search(r'[\x00-\x08\x0b-\x1f\x7f]', note[3]) or
                bool(note[1]) != bool(note[2]) or not (note[1] or note[3].strip())):
            raise ValueError('Bad feedback')
    return record


def combine(header, packets, origin):
    if not isinstance(header, dict) or set(header) != {'v', 'run', 'build', 'layout', 'watch', 'pace'}:
        raise ValueError('Unexpected header')
    rows, notes, done = [], [], 0
    for index, batch in enumerate(packets):
        if (done or index >= 900 or not isinstance(batch, dict) or
                set(batch) != {'run', 'seq', 'v', 'rows', 'notes', 'done'} or
                batch['run'] != header['run'] or type(batch['seq']) is not int or batch['seq'] != index or
                type(batch['v']) is not int or batch['v'] != 1 or type(batch['done']) is not int or
                batch['done'] not in (0,1) or not isinstance(batch['rows'],list) or
                not isinstance(batch['notes'],list) or len(batch['rows']) > 200 or len(batch['notes']) > 6 or
                not (batch['done'] or batch['rows'] or batch['notes'])):
            raise ValueError('Invalid or missing batch')
        done = batch['done']
        rows.extend(batch['rows'])
        notes.extend(batch['notes'])
    return validate(dict(header, rows=rows, notes=notes, origin=origin, complete=bool(done)))


def read_native(folder):
    if folder.parent.name not in ('owner', 'script'):
        raise ValueError('Use the operator report for remote sessions')
    def read(path):
        return json.loads(path.read_text(encoding='utf-8-sig'))
    header = read(folder / 'start.json')
    if not isinstance(header, dict) or folder.name != header.get('run'):
        raise ValueError('Session mismatch')
    return combine(header, map(read, sorted(folder.glob('[0-9][0-9][0-9][0-9].json'))), folder.parent.name)


def read_report(records):
    """Reconstruct one run from the operator's ordered playtest_reports view."""
    meta = ('run', 'build', 'layout', 'pace', 'watch')
    columns = {*meta, 'cohort', 'seq', 'done', 'body'}
    if not isinstance(records, list) or not 1 <= len(records) <= 900:
        raise ValueError('Expected one playtest with 1 to 900 packets')
    packets = []
    for row in records:
        if not isinstance(row, dict) or set(row) != columns:
            raise ValueError('Export only playtest columns')
        if any(row[k] != records[0][k] or type(row[k]) is not type(records[0][k])
               for k in (*meta, 'cohort')):
            raise ValueError('A report cannot cross sessions, builds or cohorts')
        if not isinstance(row['body'], str) or len(row['body'].encode('utf-8')) > 24576:
            raise ValueError('Unexpected packet size')
        body = json.loads(row['body'])
        if (not isinstance(body, dict) or set(body) != {'done', 'rows', 'notes'} or
                type(row['done']) is not int or row['done'] != body['done']):
            raise ValueError('Inconsistent packet')
        packets.append(dict(body, v=1, seq=row['seq'], run=row['run']))
    header = dict(v=1, **{k: records[0][k] for k in meta})
    return combine(header, packets, records[0]['cohort'])


PREFIX = re.compile(r'(?:\[[0-9.:-]+\]\[ *[0-9]+\])?LogTemp: Display: ((?:WLP1 |WL ).+)')
START = re.compile(r'WLP1 start ([a-f0-9]{8}) ([01]) ([0-3]) ([01])')
MOVE = re.compile(r'WLP1 step ((?:-?\d{1,8} ){16}-?\d{1,8})')
ORDER = re.compile(r'WL order player=\d+ action=(\d) seen=\d+ x=(-?\d+) y=(-?\d+) result=(\d)')
CROSSING = re.compile(
    r'WL crossing seq=\d+ kind=(\d) source=(-?\d+) struck=(-?\d+) from=(-?\d+),(-?\d+) '
    r'to=(-?\d+),(-?\d+) surface=(\d) cover=(\d) remaining=(-?\d+)')
KIT = re.compile(r'WL kit player=\d+ rounds=(\d) loading=(\d) shaken=(\d)')


def extract(lines, build, run):
    """Only numeric gameplay records leave this parser. Actions use the preceding sample time."""
    record = None
    ms = 0
    rows = []
    for line in lines:
        if len(line) > 480 or not (m := PREFIX.fullmatch(line.rstrip('\r\n'))):
            continue
        msg = m[1]
        if start := START.fullmatch(msg):
            if record is not None:
                raise ValueError('Multiple sessions in one file')
            record = dict(v=1, run=run, build=build, layout=start[1], rows=rows, notes=[], complete=False,
                          origin='script' if start[2] == '1' else 'owner',
                          pace=int(start[3]), watch=int(start[4]))
        elif record is None:
            continue
        elif move := MOVE.fullmatch(msg):
            step = Step(*map(int, move[1].split()))
            ms = step.ms
            rows.append([0, *step])
        elif msg.startswith('WLP1 '):
            raise ValueError('Incomplete playtest row')
        elif order := ORDER.fullmatch(msg):
            rows.append([1, ms, *map(int, order.groups())])
        elif shot := CROSSING.fullmatch(msg):
            kind, source, struck, *strike = map(int, shot.groups())
            rows.append([2, ms, kind, int(source >= 0), int(struck >= 0), *strike])
        elif kit := KIT.fullmatch(msg):
            rows.append([3, ms, *map(int, kit.groups())])
        if len(rows) > 100000:
            raise ValueError('Too many playtest rows')
    if record is None:
        raise ValueError('This log has no continuous movement record')
    return validate(record)


def obstructions(steps):
    """Require contact, movement input and very little travel before looking for retreat."""
    first = None
    for i, current in enumerate([*steps, None]):
        pushing = current and current.wall > 0 and (current.forward or current.right)
        if first is not None:
            s, last = steps[first], steps[i-1]
            if (pushing and current.wall == s.wall and current.ms - last.ms <= 250
                    and current.forward * s.forward + current.right * s.right > 0
                    and math.hypot(current.north - s.north, current.east - s.east) <= 15):
                continue
            if last.ms - s.ms >= 300 and i - first >= 4:
                reverse = False
                gone = None
                prev = last
                for j in range(i, len(steps)):
                    after = steps[j]
                    if after.ms - last.ms > 2000 or after.ms - prev.ms > 350:
                        break
                    if after.forward * s.forward + after.right * s.right < 0:
                        reverse = True
                    progress = ((after.north - last.north) * s.forward +
                                (after.east - last.east) * s.right)
                    if reverse and progress <= -50 * math.hypot(s.forward, s.right):
                        gone = after.ms
                        break
                    if progress > 35 or math.hypot(after.north-last.north, after.east-last.east) > 125:
                        break
                    prev = after
                yield dict(start=s.ms, end=last.ms, wall=s.wall, north=s.north, east=s.east,
                           contact=[s.impact_n, s.impact_e], backed_away=gone)
            first = None
        if pushing:
            first = i


def summarize(record):
    steps = [Step(*row[1:]) for row in record['rows'] if row[0] == 0]
    return dict(blocks=list(obstructions(steps)), marks=[s.ms for s in steps if s.mark],
                samples=len(steps), contact_samples=sum(s.wall > 0 for s in steps),
                gaps=sum(b.ms - a.ms > 350 for a, b in zip(steps, steps[1:])),
                carried_sprint_samples=sum(s.cargo == 1 and s.sprint for s in steps),
                min_reserve=min(s.reserve for s in steps),
                exhausted=any(s.winded for s in steps))


def store_once(path, text):
    try:
        with path.open('x', encoding='utf-8', newline='\n') as out:
            out.write(text)
    except FileExistsError:
        if path.read_text(encoding='utf-8') != text:
            raise


def save(record, directory):
    from route_view import render
    validate(record)
    folder = directory / record['origin']
    folder.mkdir(parents=True, exist_ok=True)
    name = record['run']
    report = summarize(record)
    page = render(record, report)
    store_once(folder / f'{name}.json', json.dumps(record, separators=(',', ':')))
    output = folder / f'{name}.html'
    store_once(output, page)
    return output, report


def launch_records(source, route):
    names = []
    waiting = True
    for line in source:
        if found := re.search(r'WL local record ([0-9a-f]{32})$',line):
            if not waiting or found[1] in names:
                raise RuntimeError('Overlapping recordings')
            names.append(found[1])
            waiting = False
        elif re.search(r'WL next trip serial=[1-9][0-9]*$',line):
            if route != 'home' or waiting:
                raise RuntimeError('Unexpected trip boundary')
            waiting = True
    if waiting:
        raise RuntimeError('Missing recording for this trip')
    return names


def local(route, folder):
    import dev
    import build_info
    import workshop
    ue = dev.engine_root()
    workshop_id = workshop.verify()
    pace, watch = ROUTES[route]
    if watch:
        workshop.verify_lock(workshop_id['layout'])
    build = build_info.verified(ROOT, ue, dev.REVISION)['inputs']
    run = uuid.uuid4().hex
    scratch = ROOT / 'Saved' / 'LocalOnly'
    scratch.mkdir(parents=True, exist_ok=True)
    log = scratch / f'{run}.log'
    cmd = dev.start_editor(ue, 'solo', 17777, False, log=log, sluice=bool(watch),
                           pace={2: 'full', 3: 'short'}.get(pace))
    if route == "home":
        workshop.verify_cargo()
        cmd.append("-WLHome")
    print('Local developer test. Press F8 to mark a moment. Exit to save your map.', flush=True)
    result = subprocess.run([*cmd, '-WLObserve', '-NoAnalytics'], cwd=ROOT, env=dev.build_env(2))
    with log.open(encoding='utf-8-sig', errors='replace') as source:
        matches = launch_records(source, route)
    for name in matches:
        record = read_native(ROOT / 'Saved' / 'Playtests' / 'owner' / name)
        if record['build'] != build:
            raise RuntimeError('Unexpected build identifier')
        if (record['origin'], record['pace'], record['watch']) != ('owner', pace, watch):
            raise RuntimeError('Unexpected route or scripted input')
        output, report = save(record, folder)
        print(output)
        print(f"{report['samples']} samples, {len(report['marks'])} marks, {len(report['blocks'])} pauses at obstacles.")
    return result.returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT / 'Saved' / 'Routes')
    action = parser.add_subparsers(dest='operation', required=True)
    play = action.add_parser('play')
    play.add_argument('route', choices=ROUTES)
    log = action.add_parser('extract')
    log.add_argument('log', type=Path)
    log.add_argument('--build', required=True)
    read = action.add_parser('view')
    read.add_argument('record', type=Path)
    native = action.add_parser('native')
    native.add_argument('folder', type=Path)
    report = action.add_parser('report', help="Read one ordered operator export")
    report.add_argument('file', type=Path)
    args = parser.parse_args()
    if args.operation == 'play':
        return local(args.route, args.out)
    if args.operation == 'extract':
        with args.log.open(encoding='utf-8-sig', errors='replace') as source:
            record = extract(source, args.build, uuid.uuid4().hex)
    elif args.operation == 'native':
        record = read_native(args.folder)
    elif args.operation == 'report':
        batches = json.loads(args.file.read_text(encoding='utf-8-sig'))
        record = read_report(batches)
        if not record['complete']:
            args.out = args.out / 'partial' / str(len(batches))
    else:
        record = validate(json.loads(args.record.read_text(encoding='utf-8-sig')))
    output, report = save(record, args.out)
    print(output, report)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
