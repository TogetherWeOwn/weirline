"""Verify the simulated device events driving the standard scenarios."""
import math
import os
import re
from collections import Counter

from drivers import require

BUTTONS = {
    'E': 'FaceButton_Bottom', 'Q': 'FaceButton_Right', 'B': 'FaceButton_Top',
    'One': 'FaceButton_Left', 'Two': 'FaceButton_Top', 'R': 'FaceButton_Left',
    'C': 'DPad_Left', 'N': 'DPad_Right', 'H': 'DPad_Left', 'F': 'DPad_Right',
    'LeftShift': 'LeftShoulder', 'LeftMouseButton': 'RightTrigger', 'F8': 'Special_Left',
    'MouseScrollUp': 'DPad_Up', 'MouseScrollDown': 'DPad_Down'
}
AXES = {'W': 'LeftY', 'S': 'LeftY', 'A': 'LeftX', 'D': 'LeftX'}
SWAPPED_AXES = {'W': 'RightY', 'S': 'RightY', 'A': 'RightX', 'D': 'RightX'}
SWAPPED_KEYS = dict(BUTTONS, E='RightShoulder', LeftMouseButton='LeftTrigger', One='RightTrigger',
                    Two='LeftTrigger', C='DPad_Right', N='DPad_Left', H='DPad_Right', F='DPad_Left')
ALTERNATE = b'WL0117251101KBCDELGHJIAFMNOKBFLECGHIJADMNOABCDEFGHJIKLMNOCDABEFGHIJKLMNO'
ROOM = {'W': 'DPad_Up', 'A': 'DPad_Left', 'D': 'DPad_Right', 'S': 'DPad_Down'}
KEY = re.compile(r'WL key name=(\w+) state=(down|up)$')
EDGE = re.compile(r'WL padedge action=(\w+) key=Gamepad_(\w+) value=(-?[01]) consumed=1$')
SHOT = re.compile(r'WL stickshot north=(-?\d+) east=(-?\d+)$')


def alternate_layout(folder):
    settings = folder / 'Settings'
    settings.mkdir()
    with (settings / 'Controller.txt').open('xb') as f:
        f.write(ALTERNATE)


def readings(rows, alternate=False):
    buttons = SWAPPED_KEYS if alternate else BUTTONS
    axes = SWAPPED_AXES if alternate else AXES
    expected, actual, shots = [], [], []
    clinic = False
    for line in rows:
        if 'WL start round=' in line:
            clinic = True
        if 'WL start home=' in line:
            clinic = False
        if 'WL key ' in line:
            key = KEY.search(line)
            require(key is not None, 'Unknown logical input')
            action, direction = key.groups()
            control = (ROOM if clinic else axes).get(action, buttons.get(action))
            require(control is not None, 'An action has no expected device button')
            value = -1 if not clinic and action in ('A', 'S') else 1
            expected.append((action, control, str(value if direction == 'down' else 0)))
        if 'WL padedge ' in line:
            edge = EDGE.search(line)
            require(edge is not None, 'Missing or unconsumed device edge')
            actual.append(edge.groups())
        if 'WL stickshot ' in line:
            shot = SHOT.search(line)
            require(shot is not None, 'Invalid stick shot')
            shots.append(tuple(map(int, shot.groups())))
    require(expected and actual == expected, 'Gamepad does not match the ordered scenario')
    require(len(shots) == actual.count(('LeftMouseButton', buttons['LeftMouseButton'], '1')),
            'Wrong number of trigger pulls')
    require(all(abs(math.hypot(*v)-1000) < 1 for v in shots), 'Wrong stick bearing')
    return dict(edges=len(actual), buttons=dict(Counter(e[1] for e in actual)), shots=shots)


def verify(rows, proof, alternate=False):
    if os.environ.get('WL_INPUT_PROOF') == 'pad':
        proof['pad'] = readings(rows, alternate)
        if alternate:
            proof['pad']['alternate'] = True
        proof['input'] = 'simulated gamepad events in Unreal'
