from pathlib import Path
import hashlib
import json
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import workshop


class WorkshopChecks(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        where = self.root / "Local/Intake"
        where.mkdir(parents=True)
        self.pack = where / "Intake.wlp"
        self.record = where / "Intake.json"
        self.layout = self.root / "Source/Weirline/Rules/WeirlineSite.h"
        self.layout.parent.mkdir(parents=True)
        self.layout.write_text("constexpr unsigned SiteLayout = 0xaaaaaaaau;")
        self.content = struct.pack("<4s4I", b"WLY2", 0xaaaaaaaa, 9, 3, 5) + b"proof"
        self.pack.write_bytes(self.content)
        self.receipt = {"format": "WLY2", "layout": "aaaaaaaa", "bytes": len(self.content),
                        "status": "candidate", "sha256": hashlib.sha256(self.content).hexdigest()}
        self.record.write_text(json.dumps(self.receipt))
        self.marker = "LogTemp: Display: WL art layout=aaaaaaaa layers=3 lamps=5 bytes=25"

    def test_game_and_local_receipt_must_agree(self):
        kit = workshop.verify(self.root)
        workshop.confirm(self.root, kit, [self.marker])
        for rows in ([], [self.marker, self.marker], [self.marker + "0"], [self.marker.replace("3", "2")]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                workshop.confirm(self.root, kit, rows)
        self.pack.write_bytes(self.content[:-1] + b"X")
        with self.assertRaises(ValueError):
            workshop.confirm(self.root, kit, [self.marker])

    def test_missing_kit_fails_before_launch(self):
        self.pack.unlink()
        with self.assertRaisesRegex(ValueError, "Local/Intake"):
            workshop.verify(self.root)

    def test_changed_collision_layout(self):
        self.layout.write_text("constexpr unsigned SiteLayout = 0xaaaaaaaa;")
        with self.assertRaises(ValueError):
            workshop.verify(self.root)
        self.layout.write_text("constexpr unsigned SiteLayout = 0xbbbbbbbbu;")
        with self.assertRaises(ValueError):
            workshop.verify(self.root)

    def test_wrong_kind_and_stale_receipt(self):
        for key, value in (("layout", "bbbbbbbb"), ("bytes", 24), ("status", "approved"),
                           ("format", "WLY0"), ("sha256", "0"*64)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.record.write_text(json.dumps({**self.receipt, key: value}))
                workshop.verify(self.root)
