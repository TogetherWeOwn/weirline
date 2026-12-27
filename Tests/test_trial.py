from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from trial import verify_contacts, verify_plates, verify_views


def advance():
    host, witness = [], []
    for number, (kind, who, hit, x, y, surface, cover, left) in enumerate([
        (6, -1, -1, -650, 92, 0, 0, 2), (5, -1, 21, -440, 92, 3, 0, 2),
        (5, 21, -1, -430, -315, 2, 1, 2), (6, -1, -1, -440, 92, 0, 0, 2),
        (5, 21, -1, 250, 142, 3, 0, 1), (5, 21, -1, 250, 142, 3, 0, 0),
        (5, 21, -1, -717, 355, 5, 1, 0), (5, 21, -1, 954, -410, 2, 0, 0),
        (4, 21, -1, -440, 92, 0, 0, 0), (3, 21, -1, -440, 92, 0, 0, 0)
    ], 1):
        start = "250,142" if who == -1 else "-440,92"
        host.append(f"WL crossing seq={number} kind={kind} source={who} struck={hit} "
                    f"from={start} to={x},{y} surface={surface} cover={cover} remaining={left}")
        witness.append(f"WL seen seq={number} kind={kind} source={who} surface={surface} cover={cover}")
    return host, witness


class TrialEvidence(unittest.TestCase):
    def test_return_and_two_distinct_blocked_shots(self):
        host, seen = advance()
        expected = verify_contacts(host, 21, False)
        verify_views(seen, expected)
        for i, old, new in [(1, "struck=21", "struck=22"), (2, "cover=1", "cover=0"),
                            (4, "remaining=1", "remaining=0"), (5, "to=250", "to=400"),
                            (6, "surface=5", "surface=1"), (7, "cover=0", "cover=1"),
                            (8, "kind=4", "kind=5"), (9, "source=21", "source=20")]:
            altered = host[:]
            altered[i] = altered[i].replace(old, new)
            with self.subTest(i=i), self.assertRaises(RuntimeError):
                verify_contacts(altered, 21, False)
        for damaged in (seen[:-1], seen + seen[-1:], seen[::-1], [s.replace("cover=1", "cover=0") for s in seen]):
            with self.assertRaises(RuntimeError):
                verify_views(damaged, expected)

    def test_west_needs_actual_cover_and_a_fitted_motor(self):
        frames = [f"WL plate name={name} x={x} y={y} ammo=5 remaining={left} rev={rev}"
                  for name, x, y, left, rev in [
                      ("arrival", -1042, -92, 2, 0), ("loaded", -1042, -92, 2, 1),
                      ("break", -384, -92, 2, 1), ("shelter", -218, -528, 2, 1),
                      ("west", 15, -528, 2, 1), ("rejoin", 877, -99, 2, 1), ("flow", 877, -83, 0, 2)]]
        self.assertEqual(len(verify_plates(frames, True)), 7)
        for bad in (frames[:-1], frames[1:], frames + frames[-1:], frames[::-1],
                    [s.replace("-528", "-100") for s in frames], [s.replace("ammo=5", "ammo=4") for s in frames]):
            with self.assertRaises(RuntimeError):
                verify_plates(bad, True)
