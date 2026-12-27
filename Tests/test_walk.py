from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from walk import verify


def trip():
    return [
        "WL state rev=0 phase=0 player=-1 x=-950 y=0 event=start",
        "WL view self=12 rev=0 phase=0 player=-1 x=-950 y=0",
        "WL order player=12 action=0 seen=0 x=-1042 y=92 result=0",
        "WL state rev=1 phase=1 player=12 x=0 y=0 event=order",
        "WL view self=12 rev=1 phase=1 player=12 x=0 y=0",
        "WL sprint speed=375",
        "WL order player=12 action=2 seen=1 x=-392 y=92 result=2",
        "WL order player=12 action=1 seen=1 x=-392 y=92 result=0",
        "WL state rev=2 phase=0 player=-1 x=-392 y=92 event=order",
        "WL view self=12 rev=2 phase=0 player=-1 x=-392 y=92",
        "WL order player=12 action=0 seen=2 x=-392 y=92 result=0",
        "WL state rev=3 phase=1 player=12 x=0 y=0 event=order",
        "WL view self=12 rev=3 phase=1 player=12 x=0 y=0",
        "WL walk speed=300",
        "WL order player=12 action=2 seen=3 x=872 y=4 result=0",
        "WL state rev=4 phase=2 player=12 x=950 y=0 event=order",
        "WL view self=12 rev=4 phase=2 player=12 x=950 y=0",
        "WL walk complete",
    ]


class SoloProof(unittest.TestCase):
    def test_control_only_changes_sprint(self):
        normal = trip()
        control = trip()
        control[5] = "WL sprint speed=540"
        self.assertEqual(verify(normal, False)["walk_cm_s"], verify(control, True)["walk_cm_s"])
        with self.assertRaises(RuntimeError):
            verify(control, False)
        with self.assertRaises(RuntimeError):
            verify(normal, True)

    def test_reject_silent_failures(self):
        for index, before, after in (
            (6, "result=2", "result=0"),
            (7, "player=12", "player=14"),
            (9, "x=-392", "x=-950"),
            (13, "300", "260"),
            (16, "rev=4", "rev=3"),
            (17, "complete", "aborted"),
        ):
            with self.subTest(index=index):
                rows = trip()
                rows[index] = rows[index].replace(before, after)
                with self.assertRaises(RuntimeError):
                    verify(rows, False)
        with self.assertRaises(RuntimeError):
            verify(trip() + ["Assertion failed: controller"], False)
