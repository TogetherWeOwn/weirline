from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1] / "Tools"))
from station_record import replay_station

EXE = Path(sys.argv.pop(1)).resolve()
CASE = [
    "WL state rev=0 phase=0 player=-1 x=-950 y=0 event=start",
    "WL exercise patient=7 station=protected",
    "WL station rev=2 stage=3 patient=7 tow=-1 x=-506 y=0 open=0 up=0 pack=0 holder=-1 bx=-506 by=0 action=255",
    "WL order player=8 action=0 seen=0 x=-964 y=32 result=0",
    "WL state rev=1 phase=1 player=8 x=0 y=0 event=order",
    "WL assist player=8 intent=1 seen=2 x=-515 y=0 result=4",
    "WL order player=8 action=1 seen=1 x=-515 y=0 result=0",
    "WL state rev=2 phase=0 player=-1 x=-515 y=0 event=order",
    "WL assist player=8 intent=4 seen=2 x=-515 y=0 result=7",
    "WL assist player=8 intent=1 seen=2 x=-515 y=0 result=0",
    "WL station rev=3 stage=3 patient=7 tow=8 x=-506 y=0 open=0 up=0 pack=0 holder=-1 bx=-506 by=0 action=1",
    "WL letgo player=8 x=6 y=11",
    "WL station rev=4 stage=3 patient=7 tow=-1 x=6 y=11 open=0 up=0 pack=0 holder=-1 bx=6 by=11 action=2",
    "WL assist player=9 intent=1 seen=4 x=66 y=5 result=0",
    "WL station rev=5 stage=3 patient=7 tow=9 x=6 y=11 open=0 up=0 pack=0 holder=-1 bx=6 by=11 action=1",
    "WL assist player=9 intent=3 seen=5 x=900 y=0 result=0",
    "WL station rev=6 stage=4 patient=7 tow=-1 x=950 y=0 open=0 up=0 pack=0 holder=-1 bx=950 by=0 action=3",
]


class Decisions(unittest.TestCase):
    def test_interleaved_hands_and_transfer(self):
        self.assertEqual(replay_station(EXE, CASE, None), 8)

    def test_refuse_a_different_story(self):
        for i, old, new in ((1,"protected","contested"),(4,"player=8","player=9"),(5,"result=4","result=0"),
                            (8,"result=7","result=0"),(9,"seen=2","seen=1"),(11,"x=6","x=7"),(11,"player=8","player=7"),
                            (12,"holder=-1","holder=8"),(13,"player=9","player=8"),(15,"x=900","x=600"),
                            (16,"up=0","up=1"),(16,"pack=0","pack=3")):
            with self.subTest(i=i,old=old),self.assertRaises(ValueError):
                copy = CASE.copy()
                copy[i] = copy[i].replace(old,new)
                replay_station(EXE, copy, None)
        for trail in (CASE[:1],CASE[:-1],CASE+CASE[-2:],CASE+["wrong"],CASE[1:]):
            with self.assertRaises(ValueError):
                replay_station(EXE,trail,None)


if __name__ == "__main__":
    unittest.main()
