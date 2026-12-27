from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import home


class ReceiptChecks(unittest.TestCase):
    def test_drawing_follows_transfer_at_capture(self):
        def snap(place):
            return f"WL haul name=stop x=42 y=30 serial=2 place={place} vent=0"
        begin = "WL return frame=stop"
        rows = ["WL loose core=1",begin,snap(1),begin,"WL loose core=0","WL carried core=1",
                snap(2),begin,"WL carried core=0",snap(3)]
        home.check_cargo(rows)
        for event in range(len(rows)):
            self.assertRaises(RuntimeError,home.check_cargo,rows[:event]+rows[event+1:])
        for event in ("WL return frame=stop", "WL key name=Q state=down", snap(2)):
            self.assertRaises(RuntimeError,home.check_cargo,rows[:4]+[event]+rows[4:])
        self.assertRaises(RuntimeError,home.check_cargo,["WL return frame=other",snap(3)])
        self.assertRaises(RuntimeError,home.check_cargo,rows[:5]+[snap(2),"WL carried core=1"]+rows[7:])

    start = [(1,1,0,-1,0,0), (2,1,1,82,2,0), (3,1,2,91,2,0), (4,1,3,14,2,0)]

    def test_return_and_interrupted_trip(self):
        for add in [[(5,1,4,14,2,0)], [(5,1,7,14,2,0)], [(5,5,0,-1,0,0)]]:
            self.assertEqual(home.inventory(self.start+add), (set(),{2},{},{}))

    def test_correction_once_and_only_for_that_spend(self):
        spent = self.start + [(5,1,5,14,2,0), (6,6,0,-1,0,0)]
        self.assertEqual(home.inventory(spent), (set(),set(),{},{2:5}))
        fixed = spent + [(7,6,6,-1,2,5)]
        self.assertEqual(home.inventory(fixed), (set(),{2},{},{}))
        for bad in [spent+[(7,6,6,-1,2,4)], fixed+[(8,6,6,-1,2,5)],
                    fixed+[(8,6,3,14,2,0),(9,6,5,14,2,0),(10,6,6,-1,2,5)]]:
            self.assertRaises(RuntimeError, home.inventory, bad)

    def test_reject_reorder_double_credit_substitution_and_wrong_owner(self):
        for entry in [(5,1,1,82,5,0), (5,1,4,91,2,0), (6,1,4,14,2,0), (5,5,4,14,2,0),
                      (5,1,2,91,2,0), (5,1,5,91,2,0), (5,1,4,14,3,0), (5,1,4,14,2,7),
                      (5,1,5,14,2.0,0), (5,1,8,14,2,0)]:
            self.assertRaises(RuntimeError, home.inventory, self.start+[entry])

    def test_multiple_users(self):
        next_trip = self.start + [(5,5,0,-1,0,0),(6,5,1,81,6,0),(7,5,2,82,6,0),(8,5,3,14,2,0)]
        self.assertRaises(RuntimeError, home.inventory, next_trip+[(9,5,3,14,6,0)])
        self.assertEqual(home.inventory(next_trip+[(9,5,3,82,6,0)]), (set(),set(),{14:2,82:6},{}))

    def test_reject_owner_file(self):
        for name in ["home", "../home", "0"*31, "a"*32, "1"*32+".sqlite"]:
            self.assertRaises(RuntimeError, home.load, Path.cwd(), name)


class RestartChecks(unittest.TestCase):
    def test_only_a_depot_restart_can_start_a_second_log(self):
        import fieldnotes
        one = "WL local record " + "e"*32
        two = "WL local record " + "c"*32
        boundary = "WL next trip serial=5"
        proof = [one, boundary, two]
        self.assertEqual(fieldnotes.launch_records(proof,"home"), ["e"*32,"c"*32])
        for route in ["yard","crossing","a","b"]:
            self.assertEqual(fieldnotes.launch_records([one],route),["e"*32])
            self.assertRaises(RuntimeError,fieldnotes.launch_records,proof,route)
        for bad in [[], [boundary,one], [one,two], [one,boundary], [one,boundary,one],
                    [one,boundary,boundary,two], [one,"WL next trip serial=0",two]]:
            self.assertRaises(RuntimeError,fieldnotes.launch_records,bad,"home")
