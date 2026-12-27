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
    def test_return_cargo_receipt_and_atlas_dimensions(self):
        where = self.root / "Local/Round/Cargo"
        where.mkdir(parents=True)
        receipt = where / "cargo.json"
        sheet = where / "Haul.png"
        item = where / "Core.png"
        def header(w,h):
            return b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR"+struct.pack(">IIBBBBB",w,h,8,6,0,0,0)+b"sample"
        def write():
            record = {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (item,sheet)}
            receipt.write_text(json.dumps(record))
            return record
        self.assertRaises(ValueError,workshop.verify_cargo,self.root)
        item.write_bytes(header(192,192))
        sheet.write_bytes(header(3456,960))
        self.assertEqual(write(),workshop.verify_cargo(self.root))
        sheet.write_bytes(sheet.read_bytes()+b"changed")
        self.assertRaises(ValueError,workshop.verify_cargo,self.root)
        sheet.write_bytes(header(3456,1920))
        write()
        self.assertRaises(ValueError,workshop.verify_cargo,self.root)
        sheet.write_bytes(header(3456,960))
        item.write_bytes(header(192,191))
        write()
        self.assertRaises(ValueError,workshop.verify_cargo,self.root)
        item.unlink()
        self.assertRaises(ValueError,workshop.verify_cargo,self.root)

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

    def test_station_kit_receipt_and_site(self):
        layout = workshop.verify(self.root)["layout"]
        with self.assertRaisesRegex(ValueError, "Local/Station"):
            workshop.verify_station(layout, self.root)
        where = self.root / "Local/Station"
        where.mkdir()
        bank = where / "Station.wlr"
        data = struct.pack("<4sIII", b"WLR1", 0xaaaaaaaa, 48000, 18) + bytes(8627200)
        bank.write_bytes(data)
        receipt = {"status": "candidate", "layout": layout, "format": "WLR1", "bytes": len(data),
                   "sha256": hashlib.sha256(data).hexdigest(), "takes": 18, "poses": 96, "objects": 4}
        note = where / "Station.json"
        note.write_text(json.dumps(receipt))
        self.assertEqual(workshop.verify_station(layout, self.root), receipt)
        with self.assertRaises(ValueError):
            workshop.verify_station("bbbbbbbb", self.root)
        for field, value in (("poses", 95), ("status", "approved"), ("objects", 3)):
            note.write_text(json.dumps({**receipt, field: value}))
            with self.assertRaises(ValueError):
                workshop.verify_station(layout, self.root)
        note.write_text(json.dumps(receipt))
        bank.write_bytes(data[:-1] + b"X")
        with self.assertRaises(ValueError):
            workshop.verify_station(layout, self.root)

    def test_lock_kit_must_share_the_yard_layout(self):
        layout = workshop.verify(self.root)["layout"]
        with self.assertRaisesRegex(ValueError, "Local/Sluice"):
            workshop.verify_lock(layout, self.root)
        where = self.root / "Local/Sluice"
        where.mkdir()
        bank = where / "Sluice.wlx"
        data = struct.pack("<4sIII", b"WLS1", 0xaaaaaaaa, 48000, 44) + bytes(5900000)
        bank.write_bytes(data)
        receipt = {"status": "candidate", "layout": layout, "format": "WLS1", "bytes": len(data),
                   "sha256": hashlib.sha256(data).hexdigest(), "takes": 44, "poses": 30, "flashes": 36}
        note = where / "Sluice.json"
        note.write_text(json.dumps(receipt))
        self.assertEqual(workshop.verify_lock(layout, self.root), receipt)
        with self.assertRaises(ValueError):
            workshop.verify_lock("bbbbbbbb", self.root)
        note.write_text(json.dumps({**receipt, "status": "approved"}))
        with self.assertRaises(ValueError):
            workshop.verify_lock(layout, self.root)
        note.write_text(json.dumps(receipt))
        bank.write_bytes(data[:-1] + b"X")
        with self.assertRaises(ValueError):
            workshop.verify_lock(layout, self.root)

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
