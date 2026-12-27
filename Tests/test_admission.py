from pathlib import Path
import json
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Tools'))
from admission import Recorder, temporary_config, verify_events


class ControllerAccess(unittest.TestCase):
    def test_notice_stops_control_until_the_correct_receipt(self):
        notice = 'WL study phase=0'
        accept = ' button=Gamepad_FaceButton_Bottom handled=1'
        gate = 'WL controller access phase='
        decline = [notice, gate+'0 button=Gamepad_FaceButton_Right handled=1']
        verify_events(decline, False)
        receipt = 'WL study receipt packets=0'
        play = [notice, gate+'0'+accept, gate+'4'+accept, receipt, 'WL study live scripted=1', gate+'6'+accept]
        verify_events(play, True)
        for marker in ('WL key name=W', 'WL padedge action=W', 'WLP1 step 1', 'WL study live scripted=1'):
            self.assertRaises(RuntimeError, verify_events, [*decline, marker], False)
            self.assertRaises(RuntimeError, verify_events, [*play[:3], marker, *play[3:]], True)
        for i in [0,1,2,3,5]:
            self.assertRaises(RuntimeError, verify_events, play[:i]+play[i+1:], True)
        self.assertRaises(RuntimeError, verify_events, [*decline, receipt], False)
        self.assertRaises(RuntimeError, verify_events, play, False)

    def test_recorder_is_strict_about_the_retried_body(self):
        sink = Recorder()
        admission = json.dumps({'run': sink.run}).encode()
        packet = json.dumps({'run': sink.run, 'seq': 0}).encode()
        for _ in range(2):
            self.assertEqual(sink.record('/v1/start', admission), (200, b'wrong receipt'))
        self.assertEqual(sink.record('/v1/start', admission), (200, f'{sink.run}/start'.encode()))
        self.assertEqual(sink.record('/v1/batch', packet), (503, b''))
        self.assertEqual(sink.record('/v1/batch', packet), (200, f'{sink.run}/0'.encode()))
        self.assertEqual(sink.record('/v1/batch', packet+b' '), (409, b''))
        self.assertEqual(sink.saved, {'start': admission, 0: packet})

    def test_exercise_cleans_its_own_files_and_leaves_existing_ones(self):
        with tempfile.TemporaryDirectory() as path:
            filename = Path(path)/'setting'
            with self.assertRaises(ValueError):
                with temporary_config(filename, 'one'):
                    with self.assertRaises(FileExistsError):
                        with temporary_config(filename, 'two'):
                            self.fail()
                    self.assertEqual(filename.read_text(), 'one')
                    raise ValueError('interrupted')
            self.assertFalse(filename.exists())
            with self.assertRaises(RuntimeError):
                with temporary_config(filename, 'one'):
                    filename.write_text('different')
            self.assertEqual(filename.read_text(),'different')
