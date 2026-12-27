from pathlib import Path
import sys
import unittest

from test_pair import capture
from test_walk import trip
from history import replay

EXE = Path(sys.argv.pop(1)).resolve()


class ServerRecord(unittest.TestCase):
    def test_preserve_orders_results_and_state(self):
        lines = ["LogInit: Ready"] + ["LogTemp: Display: " + row for row in capture()["host"]]
        self.assertEqual(replay(EXE, lines, None), 6)

    def test_replay_the_solo_run(self):
        rows = [r for r in trip() if r.startswith(("WL order", "WL state"))]
        self.assertEqual(replay(EXE, rows, None), 5)

    def test_reject_inconsistent_events(self):
        for index, before, after in (
            (1, "x=-1042", "x=0"),
            (3, "result=1", "result=0"),
            (4, "player=13", "player=12"),
            (4, "x=-1042", "x=-1041"),
            (5, "release", "order"),
            (6, "seen=2", "seen=4294967298"),
            (8, "x=878", "x=0"),
            (8, "action=2", "action=258"),
            (8, "y=4", "y=2147483648"),
            (9, "player=12", "player=13"),
            (10, "result=1", ""),
        ):
            with self.subTest(index=index, after=after):
                lines = capture()["host"]
                lines[index] = lines[index].replace(before, after)
                with self.assertRaises(ValueError):
                    replay(EXE, lines, None)

    def test_reject_missing_duplicate_or_reordered_events(self):
        rows = capture()["host"]
        for broken in ([], rows[:1], rows[1:], rows[:5] + rows[6:], rows[:9],
                       rows[:5] + rows[4:], rows[:5] + [rows[6], rows[5]] + rows[7:]):
            with self.subTest(history=broken), self.assertRaises(ValueError):
                replay(EXE, broken, None)

    def test_replay_manual_drop_and_unavailable_pawn(self):
        rows = capture()["host"][:3] + [
            "WL order player=13 action=1 seen=1 x=-300 y=2 result=0",
            "WL state rev=2 phase=0 player=-1 x=-300 y=2 event=order",
            "WL order player=13 action=0 seen=2 x=-305 y=2 result=0",
            "WL state rev=3 phase=1 player=13 x=0 y=0 event=order",
            "WL release player=13 x=-2000 y=-2000",
            "WL state rev=4 phase=0 player=-1 x=-300 y=2 event=release",
        ]
        self.assertEqual(replay(EXE, rows, None), 4)


if __name__ == "__main__":
    unittest.main(verbosity=2)
