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
    'LeftShift': 'LeftShoulder', 'LeftMouseButton': 'RightTrigger', 'F8': 'Special_Left'
}
AXES = {'W': 'LeftY', 'S': 'LeftY', 'A': 'LeftX', 'D': 'LeftX'}
ROOM = {'W': 'DPad_Up', 'A': 'DPad_Left', 'D': 'DPad_Right', 'S': 'DPad_Down'}
KEY = re.compile(r'WL key name=(\w+) state=(down|up)$')
EDGE = re.compile(r'WL padedge action=(\w+) key=Gamepad_(\w+) value=(-?[01]) consumed=1$')
SHOT = re.compile(r'WL stickshot north=(-?\d+) east=(-?\d+)$')


def readings(rows):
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
            default = (ROOM if clinic else AXES).get(action, BUTTONS.get(action))
            require(default is not None, 'An action has no expected device button')
            value = -1 if not clinic and action in ('A', 'S') else 1
            expected.append((action, default, str(value if direction == 'down' else 0)))
        if 'WL padedge ' in line:
            edge = EDGE.search(line)
            require(edge is not None, 'Missing or unconsumed device edge')
            actual.append(edge.groups())
        if 'WL stickshot ' in line:
            shot = SHOT.search(line)
            require(shot is not None, 'Invalid stick shot')
            shots.append(tuple(map(int, shot.groups())))
    require(expected and actual == expected, 'Gamepad does not match the ordered scenario')
    require(len(shots) == actual.count(('LeftMouseButton', 'RightTrigger', '1')),
            'Wrong number of trigger pulls')
    require(all(abs(math.hypot(*v)-1000) < 1 for v in shots), 'Wrong stick bearing')
    return dict(edges=len(actual), buttons=dict(Counter(e[1] for e in actual)), shots=shots)


def verify(rows, proof):
    if os.environ.get('WL_INPUT_PROOF') == 'pad':
        proof['pad'] = readings(rows)
        proof['input'] = 'simulated gamepad events in Unreal'
