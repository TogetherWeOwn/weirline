from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from dev import start_editor
from pace import Sample, verify_stride


def journey(short):
    # A simple independent example with two sprints separated by a walking recovery.
    x = -1042.
    for i in range(1, 200):
        t = i/30
        held = t < 2.5 or t > 4.12
        gassed = short and 1.73 <= t <= 3.2
        speed = 540 if held and not gassed else 300
        wind = 100 - min(max(t-.034, 0), 1.7 if short else 2.46)*100/(1.7 if short else 4.8)
        wind += max(0, min(t,4.12) - (2.08 if short else 2.82))*100/4.5
        wind -= max(0,t-4.12)*100/(1.7 if short else 4.8)
        yield Sample(round(t*1000), round(x), -92, speed, round(wind), int(gassed), int(held), 3 if short else 2)
        if x >= 825:
            break
        x += speed/30


class EnduranceChecks(unittest.TestCase):
    def test_equal_speed_and_early_exhaustion(self):
        for short, name in [(True, "short"), (False, "full")]:
            run = list(journey(short))
            proof = verify_stride(run, name)
            self.assertEqual(bool(proof["exhausted_ms"]), short)
            for i, change in [(33, dict(speed=375)), (38, dict(y=0)), (36, dict(ms=4135)),
                              (20, dict(x=90)), (85, dict(speed=450)), (0, dict(wind=36)),
                              (60, dict(shift=0)), (99, dict(rate=1)), (-1, dict(speed=300))]:
                bad = run[:]
                bad[i] = bad[i]._replace(**change)
                with self.subTest(step=i, field=change), self.assertRaises(RuntimeError):
                    verify_stride(bad, name)
            with self.assertRaises(RuntimeError):
                verify_stride(run[:41]+run[42:], name)
            with self.assertRaises(RuntimeError):
                verify_stride(run, "full" if short else "short")

    def test_only_host_picks_one_rule(self):
        with patch.object(Path, "is_file", return_value=True):
            for who in ("solo", "host"):
                cmd = start_editor(Path("."), who, 18080, False, sluice=True, pace="short")
                self.assertTrue(cmd[2].endswith("?Pace=short?Sluice=1"))
                self.assertNotIn("Burden",cmd[2])
            for role, control, pace in [("join",False,"full"), ("host",True,"short"), ("solo",False,"x")]:
                with self.assertRaises(ValueError):
                    start_editor(Path("."), role, 18080, control, pace=pace)
