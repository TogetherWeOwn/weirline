from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from escort import contacts


class PartnerTests(unittest.TestCase):
    def test_only_the_partner_fired(self):
        rows = [
            "WL crossing seq=1 kind=6 source=-1 struck=-1 from=250,142 to=-660,-92 surface=0 cover=0 remaining=2",
            "WL crossing seq=2 kind=5 source=7 struck=-1 from=-512,-92 to=250,142 surface=3 cover=0 remaining=1",
            "WL crossing seq=3 kind=5 source=7 struck=-1 from=-512,-92 to=250,142 surface=3 cover=0 remaining=0"
        ]
        self.assertEqual(contacts(rows,7),[(1,6,-1,0,0),(2,5,7,3,0),(3,5,7,3,0)])
        for old,new in (("source=7","source=8"), ("struck=-1","struck=8"), ("from=-512","from=-1042"),
                        ("to=250","to=240"), ("remaining=0","remaining=2"), ("cover=0","cover=1"),
                        ("surface=3","surface=5"), ("seq=2","seq=3"), ("kind=6","kind=5")):
            with self.subTest(old=old), self.assertRaises(RuntimeError):
                contacts([s.replace(old,new) for s in rows],7)
        with self.assertRaises(RuntimeError):
            contacts(rows[1:],7)
        with self.assertRaises(RuntimeError):
            contacts(rows + rows[2:],7)
