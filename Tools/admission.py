"""Drive the Windows editor via controller events against an isolated loopback recorder."""
from __future__ import annotations

import argparse
from contextlib import contextmanager, ExitStack
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import secrets
import subprocess as sp
import threading
import uuid

import build_info
import dev
from drivers import require, verify_processes
import fieldnotes
import pad
import walk
import workshop


class Recorder:
    def __init__(self):
        self.run = secrets.token_hex(16)
        self.ticket = secrets.token_hex(32)
        self.requests = 0
        self.attempts = []
        self.saved = {}

    def record(self, path, body):
        data = json.loads(body)
        if path not in ('/v1/start', '/v1/batch') or data['run'] != self.run:
            return 400, b''
        key = 'start' if path == '/v1/start' else data['seq']
        self.attempts.append(key)
        if self.saved.setdefault(key, body) != body:
            return 409, b''
        if key == 'start' and self.attempts.count(key) <= 2:
            return 200, b'wrong receipt'
        if key == 0 and self.attempts.count(key) == 1:
            return 503, b''
        return 200, f'{self.run}/{key}'.encode('ascii')


@contextmanager
def local_receiver(recorder):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def parse_request(self):
            recorder.requests += 1
            return super().parse_request()

        def do_POST(self):
            length = int(self.headers.get('Content-Length', 0))
            if (self.headers.get('Authorization') != 'Bearer ' + recorder.ticket or
                    self.headers.get_content_type() != 'application/json' or not 0 < length <= 24576):
                self.send_error(400)
                return
            status, body = recorder.record(self.path, self.rfile.read(length))
            self.send_response(status)
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    with HTTPServer(('127.0.0.1', 0), Handler) as service:
        thread = threading.Thread(target=service.serve_forever)
        thread.start()
        try:
            yield 'http://127.0.0.1:' + str(service.server_port)
        finally:
            service.shutdown()
            thread.join()


@contextmanager
def temporary_config(destination, value):
    destination.parent.mkdir(exist_ok=True, parents=True)
    with destination.open('x', encoding='ascii') as f:
        f.write(value)
    try:
        yield
    finally:
        require(destination.read_text(encoding='ascii') == value, 'Test configuration changed during play')
        destination.unlink()


def verify_events(rows, play):
    verify_processes({'pilot': rows}, False)
    start = 'WL controller access phase='
    clicks = [line.split(start, 1)[1] for line in rows if start in line]
    accept, decline = [f' button=Gamepad_FaceButton_{key} handled=1' for key in ('Bottom', 'Right')]
    require(clicks == (['0'+accept, '4'+accept, '6'+accept] if play else ['0'+decline]),
            'Missing notice, retry, refusal or exit input')
    require(sum(line.endswith('WL study phase=0') for line in rows) == 1, 'Expected one notice')
    waiting = True
    for line in rows:
        if 'WL study receipt packets=0' in line:
            require(play and waiting, 'Unexpected admission')
            waiting = False
        if waiting:
            require(not any(term in line for term in ('WLP1 step', 'WL key ', 'WL padedge ', 'WL study live')),
                    'Moved before admission')
    require(waiting == (not play), 'Expected a receipt only after agreement')


def verify_record(recorder, run, build, folder):
    header = (run / 'start.json').read_bytes()
    require(header == recorder.saved['start'], 'Mismatched admission')
    require((run / 'admitted').read_text() == recorder.run + '/start' and (run / 'complete').is_file(),
            'Missing local completion')
    packets = []
    for i, file in enumerate(sorted(run.glob('[0-9][0-9][0-9][0-9].json'))):
        require(file.read_bytes() == recorder.saved[i] and
                Path(str(file)+'.ok').read_text() == f'{recorder.run}/{i}', 'Mismatched receipt')
        packets.append(json.loads(recorder.saved[i]))
    require(recorder.attempts == ['start']*3 + [0] + list(range(len(packets))) and
            len(recorder.saved) == len(packets)+1, 'Unexpected delivery order')
    result = fieldnotes.combine(json.loads(header), packets, 'script')
    require(result['build'] == build and result['complete'] and
            [n[1:] for n in result['notes']] == [[1, 1, 'go'], [0, 0, '1']], 'Wrong report or missing answer')
    page, info = fieldnotes.save(result, folder/'Reports')
    require(page.is_file() and len(info['marks']) == 1 and info['blocks'] and
            info['blocks'][0]['backed_away'] and not info['gaps'], 'Unexpected contact or missing movement')
    return dict(packets=len(packets), rows=len(result['rows']), notes=len(result['notes']))


def exercise(play):
    root, ue = dev.ROOT, dev.engine_root()
    build = build_info.verified(root, ue, dev.REVISION)
    kit = workshop.verify()
    recorder = Recorder()
    run = root / 'Saved/Playtests/delivery' / recorder.run
    folder = root / 'Saved/Proof' / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print('Access proof', folder, flush=True)
    log = folder / 'pilot.log'
    service = root / 'Local/Study/Service.txt'
    invite = root / 'Saved/Playtests/Invite.txt'
    require(not run.exists() and not service.exists() and not invite.exists(), 'Use a clean development checkout')
    cmd = dev.start_editor(ue, 'solo', 17963, False, log, 'barrier', None)
    cmd.remove('-nullrhi')
    cmd += ['-WLInvite', '-WLProofCase=' + ('5' if play else '2'), '-WLFrames=' + folder.name,
            '-RenderOffScreen', '-windowed', '-ResX=800', '-ResY=600']
    for switch in ('-WLPadTest', '-WLController'):
        if switch not in cmd:
            cmd.append(switch)
    with ExitStack() as stack:
        site = stack.enter_context(local_receiver(recorder))
        stack.enter_context(temporary_config(service, site))
        stack.enter_context(temporary_config(invite, recorder.run + '.' + recorder.ticket))
        with (folder / 'pilot.stdout').open('xb') as out:
            sp.run(cmd, cwd=root, env=dev.build_env(3), stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
                   check=True, timeout=160, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
    require(not service.exists() and not invite.exists(), 'Test configuration remained')
    text = log.read_text(encoding='utf-8-sig', errors='replace')
    require(recorder.ticket not in text, 'Invitation appeared in the log')
    rows = text.splitlines()
    verify_events(rows, play)
    require(recorder.requests == len(recorder.attempts), 'Unexpected request')
    workshop.confirm(root, kit, rows)
    images = ['notice.png']
    report = {}
    if play:
        report = verify_record(recorder, run, build['inputs'], folder)
        report['input'] = pad.readings(rows)
        images += ['retry.png','controls.png','threshold.png','swapped.png','letters.png','answer.png']
    else:
        require(not recorder.attempts and not run.exists(), 'Decline submitted something')
    frames = walk.check_frames(folder, (800, 600), images)
    require(build == build_info.verified(root, ue, dev.REVISION), 'Build changed')
    proof = dict(play=play, build=build['inputs'], saved=report, attempts=recorder.attempts,
                 frames={n: build_info.digest(folder/n) for n in frames})
    (folder/'pass.json').write_text(json.dumps(proof, indent=2)+'\n', encoding='utf-8')
    print('PASS controller access', 'retry' if play else 'decline',
          'sent', len(recorder.attempts), 'saved', len(recorder.saved), 'rows', report.get('rows', 0))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('case', choices=['decline', 'retry'])
    exercise(parser.parse_args().case == 'retry')
