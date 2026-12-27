from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import pad
import controller
import dev


class InputEvidence(unittest.TestCase):
    def test_players_can_receive_buttons_without_saving_pictures(self):
        with patch.object(Path, "is_file", return_value=True):
            for role in ("porter", "relief-break", "witness"):
                for device in ("pad", "keyboard"):
                    with patch.dict("os.environ", WL_INPUT_PROOF=device):
                        cmd = dev.start_editor(Path("."), "join", 17951, False, probe=role)
                    receives = role != "witness" and device == "pad"
                    self.assertEqual("-RenderOffScreen" in cmd, receives)
                    self.assertNotEqual("-nullrhi" in cmd, receives)
                    self.assertEqual("-WLPadTest" in cmd, device == "pad")
                    self.assertFalse(any(x.startswith("-WLFrames=") for x in cmd))

    def test_device_change_during_setup(self):
        first = 'WL select index=2 gamepad=1'
        ready = 'WL live stick readings and neutral verified mixed=1'
        saved = 'WL layout reloaded after swap and restore'
        form = ['WL slate button=Gamepad_DPad_Up handled=1'] * 23
        lost = ['WL controller loss cleared trip exit', 'WL controller loss cleared feedback exit',
                'WL controller loss preserved draft and answer']
        rows = [first, lost[0], ready, saved, *form[:1], lost[1], *form[1:17], lost[2], *form[17:]]
        _, played = controller.check_setup(rows, True)
        self.assertEqual(played, rows[1:])
        self.assertRaises(RuntimeError, controller.check_setup, rows, False)
        for i in range(len(rows)):
            self.assertRaises(RuntimeError, controller.check_setup, rows[:i] + rows[i+1:], True)
        for bad in ([first, *rows], ['WL local record', *rows], [*rows, lost[-1]], [*rows, form[0]],
                    [*rows, 'LogTemp: Error: missed']):
            self.assertRaises(RuntimeError, controller.check_setup, bad, True)
        clean = [first, ready[:-1] + '0', saved, *form]
        controller.check_setup(clean, False)
        self.assertRaises(RuntimeError, controller.check_setup, [*clean, lost[0]], False)

    def test_device_receipts_across_the_visit(self):
        rows = [
            'WL key name=LeftMouseButton state=down',
            'WL padedge action=LeftMouseButton key=Gamepad_RightTrigger value=1 consumed=1',
            'WL stickshot north=-800 east=600',
            'WL key name=LeftMouseButton state=up',
            'WL padedge action=LeftMouseButton key=Gamepad_RightTrigger value=0 consumed=1',
            'WL start round=1',
            'WL key name=W state=down',
            'WL padedge action=W key=Gamepad_DPad_Up value=1 consumed=1',
            'WL key name=W state=up',
            'WL padedge action=W key=Gamepad_DPad_Up value=0 consumed=1',
            'WL start home=1',
            'WL key name=S state=down',
            'WL padedge action=S key=Gamepad_LeftY value=-1 consumed=1',
            'WL key name=S state=up',
            'WL padedge action=S key=Gamepad_LeftY value=0 consumed=1',
        ]
        self.assertEqual(pad.readings(rows)['shots'], [(-800, 600)])
        other = [line.replace('RightTrigger', 'LeftTrigger').replace('LeftY', 'RightY') for line in rows]
        self.assertEqual(pad.readings(other, alternate=True)['shots'], [(-800, 600)])
        self.assertRaises(RuntimeError, pad.readings, other)
        self.assertRaises(RuntimeError, pad.readings, rows, True)
        for missing in range(len(rows)):
            with self.subTest(missing=missing):
                self.assertRaises(RuntimeError, pad.readings, rows[:missing]+rows[missing+1:])
        for index, before, wrong in [(1, 'RightTrigger', 'LeftTrigger'), (2, '600','500'),
                                     (7,'consumed=1','consumed=0'), (12,'value=-1','value=1')]:
            changed = rows.copy()
            changed[index] = rows[index].replace(before, wrong)
            self.assertRaises(RuntimeError, pad.readings, changed)

    def test_key_only_or_unmatched_action_is_not_a_device_test(self):
        for rows in [[], ['WL key name=E state=down'], ['WL padedge action=Q key=Gamepad_FaceButton_Right value=1 consumed=1']]:
            self.assertRaises(RuntimeError, pad.readings, rows)
