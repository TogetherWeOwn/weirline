from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from sights import geometry


class Sights(unittest.TestCase):
    def setUp(self):
        compass = [(1000, 0), (707, 707), (0, 1000), (-707, 707),
                   (-1000, 0), (-707, -707), (0, -1000), (707, -707)]
        self.shots = compass * 2
        self.barrels = [(i, i % 8 * 45, 600, 400) for i in range(16)]
        self.sights = []
        for i, (n, e) in enumerate(self.shots):
            ratio = 1280 / (2500 if i < 8 else 1300)
            self.sights.append((i, 640, 400, 640 + e * ratio, 400 - n * .715 * ratio))

    def test_reticle_at_both_zooms(self):
        results = geometry((1280, 800), self.sights, self.barrels, self.shots)
        self.assertEqual(len(results), 16)
        self.assertEqual(results[0]['center'], [640, 276])
        self.assertEqual(results[10]['center'], [764, 400])
        self.assertEqual(results[14]['center'], [516, 400])

    def test_wrong_camera_axis_or_shot(self):
        def reject(sights, barrels, shots):
            self.assertRaises(RuntimeError, geometry, (1280, 800), sights, barrels, shots)

        reject(self.sights[:-1], self.barrels[:-1], self.shots[:-1])
        reject([*self.sights[:8], (8, *self.sights[0][1:]), *self.sights[9:]], self.barrels, self.shots)
        reject([(0, 640, 400, 640, 766), *self.sights[1:]], self.barrels, self.shots)
        reject(self.sights, self.barrels, [(-1000, 0), *self.shots[1:]])
        reject(self.sights, [self.barrels[1], *self.barrels[1:]], self.shots)
        reject(self.sights, [(0, 0, 1281, 200), *self.barrels[1:]], self.shots)
