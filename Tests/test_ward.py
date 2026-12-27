from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from ward import check_records


class Clinic(unittest.TestCase):
    def setUp(self):
        actions = [0, 1, 3, 4, 5, 6, 7, 10]
        self.host = []
        self.client = ["WL view self=42 rev=0 phase=0 player=-1 x=-950 y=0",
                       "WL viewed step=0 actor=-1 cap=0 source=0 decision=0"]
        for n, action in enumerate(actions):
            evidence = int(n >= 6)
            decision = 2 if n == 7 else 0
            self.host.append(f"WL ward player=42 seen={n} action={action} reply=0 phase={n+1} "
                             f"loose=0 lead={evidence} result={decision}")
            self.client.append(f"WL viewed step={n+1} actor=42 cap=0 source={evidence} decision={decision}")

    def check(self, changes, mate):
        return check_records({"host": changes, "pilot": self.client, "mate": mate}, 2)

    def test_return_and_late_copy(self):
        self.assertEqual(len(self.check(self.host, self.client)), 8)
        with self.assertRaises(RuntimeError):
            self.check(self.host, self.client[:-1])
        with self.assertRaises(RuntimeError):
            self.check(self.host, self.client[:-1] + [self.client[-1].replace("decision=2", "decision=1")])

    def test_invalid_claims(self):
        for index in range(8):
            with self.assertRaises(RuntimeError):
                self.check(self.host[:index]+self.host[index+1:], self.client)
            with self.assertRaises(RuntimeError):
                self.check(self.host[:index+1]+self.host[index:], self.client)
            other = self.host[:]
            other[index] = other[index].replace("player=42", "player=43")
            with self.assertRaises(RuntimeError):
                self.check(other, self.client)
