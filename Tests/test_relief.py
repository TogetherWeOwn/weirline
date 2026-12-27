from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from relief import Case, check_case


class StationCaptures(unittest.TestCase):
    def test_seal_survives_relay_and_only_the_returned_owner_banks(self):
        helpers = {"owner": 4, "first": 5, "pilot": 6}
        start = Case(2, 3, 4, -1, -506, 0, 0, 0, 0, -1, -506, 0, 255)
        trail = [start]
        for change in (dict(tow=5,action=1), dict(tow=-1,action=2,x=-125,bx=-125),
                       dict(tow=6,action=1), dict(tow=-1,action=2,x=240,bx=240),
                       dict(tow=6,action=1), dict(tow=-1,stage=4,action=3,x=950,bx=950),
                       dict(up=1,action=7), dict(holder=4,pack=2,action=4), dict(pack=3,action=5)):
            trail.append(trail[-1]._replace(revision=trail[-1].revision+1, **change))
        check_case(trail, helpers, "protected", False, True)
        for k, row in enumerate(trail):
            for field in Case._fields:
                damaged = row._replace(**{field: getattr(row,field)+5000})
                with self.subTest(step=k,field=field), self.assertRaises(RuntimeError):
                    check_case(trail[:k]+[damaged]+trail[k+1:],helpers,"protected",False,True)
            with self.subTest(missing=k), self.assertRaises(RuntimeError):
                check_case(trail[:k]+trail[k+1:],helpers,"protected",False,True)
        with self.assertRaises(RuntimeError):
            check_case(trail, {**helpers,"first":6}, "protected", False, True)

    def test_on_site_treatment_cannot_move_the_patient(self):
        start = Case(1,1,2147483647,-1,-506,0,0,0,0,-1,0,0,255)
        finish = start._replace(stage=2,revision=2,action=0)
        check_case([start,finish],{"pilot":1},"aid",True,False)
        with self.assertRaises(RuntimeError):
            check_case([start,finish._replace(x=950)],{"pilot":1},"aid",True,False)
