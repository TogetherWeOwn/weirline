from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from pair import verify


def capture():
    return {
        "host": [
            "WL state rev=0 phase=0 player=-1 x=-950 y=0 event=start",
            "WL order player=13 action=0 seen=0 x=-1042 y=92 result=0",
            "WL state rev=1 phase=1 player=13 x=0 y=0 event=order",
            "WL order player=12 action=0 seen=0 x=-858 y=92 result=1",
            "WL release player=13 x=-1042 y=92",
            "WL state rev=2 phase=0 player=-1 x=-1042 y=92 event=release",
            "WL order player=12 action=0 seen=2 x=-1020 y=92 result=0",
            "WL state rev=3 phase=1 player=12 x=0 y=0 event=order",
            "WL order player=12 action=2 seen=3 x=878 y=4 result=0",
            "WL state rev=4 phase=2 player=12 x=950 y=0 event=order",
            "WL order player=12 action=2 seen=3 x=882 y=4 result=1",
        ],
        "left": [
            "WL view self=12 rev=0 phase=0 player=-1 x=-950 y=0",
            "WL view self=12 rev=1 phase=1 player=13 x=0 y=0",
            "WL reply result=1",
            "WL view self=12 rev=2 phase=0 player=-1 x=-1042 y=92",
            "WL view self=12 rev=3 phase=1 player=12 x=0 y=0",
            "WL view self=12 rev=4 phase=2 player=12 x=950 y=0",
            "WL reply result=1",
        ],
        "right": ["WL view self=13 rev=1 phase=1 player=13 x=0 y=0"],
        "late": ["WL view self=14 rev=4 phase=2 player=12 x=950 y=0"],
    }


class TraceReader(unittest.TestCase):
    def test_valid_trace(self):
        proof = verify(capture())
        self.assertEqual((proof["winner"], proof["delivered_by"]), ("right", "left"))

    def test_delay_and_loss_must_be_confirmed_by_every_process(self):
        def impaired():
            lines = capture()
            for rows in lines.values():
                rows[:0] = ["LogNet: PktLag set to 65", "LogNet: PktLoss set to 2"]
            return lines

        self.assertEqual(verify(impaired(), True)["simulation_requested"], {"PktLag": 65, "PktLoss": 2})
        with self.assertRaises(RuntimeError):
            verify(impaired())
        with self.assertRaises(RuntimeError):
            verify(capture(), True)
        for role in capture():
            with self.subTest(role=role):
                lines = impaired()
                lines[role][1] = "Command line: -PktLag=65 -PktLoss=2"
                with self.assertRaises(RuntimeError):
                    verify(lines, True)
                lines = impaired()
                lines[role].append("LogNet: PktLag set to 0")
                with self.assertRaises(RuntimeError):
                    verify(lines, True)

    def test_reject_partial_or_contradictory_evidence(self):
        for role, index, before, after in (
            ("host", 10, "result=1", "result=0"),
            ("host", 4, "player=13", "player=12"),
            ("host", 5, "release", "order"),
            ("late", 0, "self=14", "self=12"),
            ("left", 3, "x=-1042", "x=-950"),
            ("right", 0, "player=13", "player=12"),
            ("left", -1, "result=1", "result=0"),
            ("late", 0, "rev=4", "rev=1"),
        ):
            with self.subTest(role=role, line=index):
                lines = capture()
                lines[role][index] = lines[role][index].replace(before, after)
                with self.assertRaises(RuntimeError):
                    verify(lines)

    def test_reject_duplicate_and_missing_states(self):
        for actor in ("host", "left", "right", "late"):
            with self.subTest(actor=actor):
                lines = capture()
                lines[actor].clear()
                with self.assertRaises(RuntimeError):
                    verify(lines)
        lines = capture()
        lines["host"].append(lines["host"][-2])
        with self.assertRaises(RuntimeError):
            verify(lines)

    def test_faults_in_any_process_override_a_complete_delivery(self):
        for role in capture():
            for fault in ("LogEnhancedInput: Error: Null player input",
                          "LogHttpListener: Error: Unable to bind",
                          "LogNetPackageMap: Warning: FNetGUIDCache::SupportsObject: BoxComponent /Engine/Maps/Entry.WeirlineYard.Ground NOT Supported."):
                with self.subTest(role=role, fault=fault):
                    lines = capture()
                    lines[role].append(fault)
                    with self.assertRaises(RuntimeError):
                        verify(lines)

    def test_reverse_requires_the_second_connection_to_win(self):
        lines = capture()
        self.assertEqual(verify(lines, reverse=True)["winner"], "right")
        lines["left"], lines["right"] = lines["right"], lines["left"]
        self.assertEqual(verify(lines)["winner"], "left")
        with self.assertRaisesRegex(RuntimeError, "second connection"):
            verify(lines, reverse=True)

    def test_late_arrival_has_a_new_identity(self):
        for who in ("12", "13"):
            with self.subTest(player=who):
                lines = capture()
                lines["late"][0] = lines["late"][0].replace("self=14", f"self={who}")
                with self.assertRaisesRegex(RuntimeError, "late joiner"):
                    verify(lines)

    def test_both_claimants_start_at_distinct_pad_positions(self):
        for bad in ("x=55 y=79", "x=-1042 y=92"):
            lines = capture()
            lines["host"][3] = lines["host"][3].replace("x=-858 y=92", bad)
            with self.subTest(where=bad), self.assertRaisesRegex(RuntimeError, "loading pad"):
                verify(lines)
