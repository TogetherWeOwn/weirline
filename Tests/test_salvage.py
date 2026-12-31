from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import salvage


PAGES = ("Arrival Off On Full Tag Easy Tight Sign Signed Lock Morning Read Mismatch Listen Drunk "
         "Untouched Pipe Cup FoundPipe FoundCup Reserve Audit Taps Cot Desk Dock").split()


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def png(width, height, *, chunks=None, interlaced=False, depth=8, color=6):
    if chunks is None:
        chunks = chunk(b"IDAT", zlib.compress(bytes((width * 4 + 1) * height)))
    header = struct.pack(">IIBBBBB", width, height, depth, color, 0, 0, interlaced)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunks + chunk(b"IEND", b"")


class ReachedEditor(Exception):
    pass


class SalvagePreflight(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.clinic = self.root / "Local/Round"
        self.icons = self.root / "Local/Salvage"
        self.clinic.mkdir(parents=True)
        self.icons.mkdir()
        self.book = self.clinic / "Book.txt"
        self.pages = [f"{key}|Synthetic|Fixture" for key in PAGES]
        self.book.write_text("\n".join(self.pages), encoding="utf-8-sig")
        for cue in "prime fill cap tally latch paper cup boot".split():
            (self.clinic / f"{cue}.pcm").write_bytes(b"\0\0")
        for image in "Dry Flow Rise Book New Beds Off On porter flask tight loose drunk key tag cup".split():
            (self.clinic / f"{image}.png").write_bytes(png(1, 1))
        for icon in ("crate", "filter", "plate"):
            (self.icons / f"{icon}.png").write_bytes(png(192, 192))

        self.enterContext(patch.object(salvage.dev, "ROOT", self.root))
        self.enterContext(patch.object(salvage.dev, "engine_root"))
        self.enterContext(patch.object(salvage.build_info, "verified"))
        self.enterContext(patch.object(salvage.workshop, "verify", return_value={"layout": "aaaaaaaa"}))
        self.enterContext(patch.object(salvage.workshop, "verify_lock"))
        self.enterContext(patch.object(salvage.workshop, "verify_cargo"))
        self.editor = self.enterContext(patch.object(salvage.dev, "start_editor", side_effect=ReachedEditor))

    def reject(self, message):
        with self.assertRaisesRegex(ValueError, message):
            salvage.exercise("mouse", False)
        self.editor.assert_not_called()
        self.assertFalse((self.root / "Saved").exists())

    def test_complete_kit_passes_on_repeat_with_optional_files_out_of_scope(self):
        with self.assertRaises(ReachedEditor):
            salvage.exercise("mouse", False)
        (self.clinic / "Pressure").mkdir()
        (self.clinic / "Pressure/pressure.pcm").write_bytes(b"?")
        (self.clinic / "filter.png").write_bytes(b"?")
        self.book.write_bytes("\r\n".join(self.pages + ["arrival|Repeat|Fixture"]).encode("utf-16"))
        with self.assertRaises(ReachedEditor):
            salvage.exercise("pad", True)
        self.assertEqual(self.editor.call_count, 2)

    def test_split_image_stream_and_interlaced_single_pixel(self):
        compressed = zlib.compress(bytes(5))
        chunks = chunk(b"IDAT", compressed[:2]) + chunk(b"IDAT", compressed[2:])
        image = self.clinic / "Dry.png"
        note = chunk(b"tEXt", b"source\x00test")
        image.write_bytes(png(1, 1, chunks=chunk(b"IDAT", compressed[:2]) + note +
                              chunk(b"IDAT", compressed[2:])))
        self.reject(image.name)
        image.write_bytes(png(1, 1, chunks=note + chunks + note, interlaced=True))
        with self.assertRaises(ReachedEditor):
            salvage.exercise("pad", False)

    def test_clinic_palette_precedes_indexed_pixels(self):
        image = self.clinic / "Dry.png"
        palette = chunk(b"PLTE", bytes(6))
        pixels = chunk(b"IDAT", zlib.compress(bytes(2)))
        for case, chunks in (
            ("missing", pixels),
            ("late", pixels + palette),
            ("duplicate", palette + palette + pixels),
            ("empty", chunk(b"PLTE", b"") + pixels),
            ("partial entry", chunk(b"PLTE", bytes(2)) + pixels),
            ("too many entries", chunk(b"PLTE", bytes(9)) + pixels),
        ):
            with self.subTest(case=case):
                image.write_bytes(png(1, 1, chunks=chunks, depth=1, color=3))
                self.reject(image.name)
        image.write_bytes(png(1, 1, chunks=palette + pixels, depth=1, color=0))
        self.reject(image.name)
        image.write_bytes(png(1, 1, chunks=palette + pixels, depth=1, color=3))
        with self.assertRaises(ReachedEditor):
            salvage.exercise("pad", False)

    def test_clinic_checks_decoded_palette_indices_before_launch(self):
        image = self.clinic / "Dry.png"
        fixtures = (
            ("one bit", 1, 1, 1, False, b"\x00\x80", 1),
            ("four bits", 2, 1, 4, False, b"\x00\x23", 3),
            ("Sub", 2, 1, 8, False, b"\x01\x02\x01", 3),
            ("Up", 1, 2, 8, False, b"\x00\x02\x02\x01", 3),
            ("Average", 2, 2, 8, False, b"\x00\x01\x04\x03\x02\x02", 5),
            ("Paeth", 2, 2, 8, False, b"\x00\x03\x05\x04\xfe\x03", 6),
            ("Adam7 later pass", 2, 1, 2, True, b"\x00\x40\x00\x80", 2),
        )
        for valid in (False, True):
            for case, width, height, depth, interlaced, raster, index in fixtures:
                with self.subTest(case=case, valid=valid):
                    palette = chunk(b"PLTE", bytes(3 * (index + valid)))
                    data = palette + chunk(b"IDAT", zlib.compress(raster))
                    image.write_bytes(png(width, height, chunks=data, depth=depth, color=3,
                                          interlaced=interlaced))
                    if valid:
                        with self.assertRaises(ReachedEditor):
                            salvage.exercise("mouse", False)
                    else:
                        self.reject(image.name)

    def test_clinic_ignores_padding_and_resets_filters_between_adam7_passes(self):
        image = self.clinic / "Dry.png"
        palette = chunk(b"PLTE", bytes(6))
        # Two one-pixel passes. The second Up row has no predecessor.
        raster = b"\x00\x7f\x02\x7f"
        chunks = palette + chunk(b"IDAT", zlib.compress(raster))
        image.write_bytes(png(2, 1, chunks=chunks, depth=2, color=3, interlaced=True))
        with self.assertRaises(ReachedEditor):
            salvage.exercise("mouse", False)

    def test_unusable_image_data_fails_before_launch(self):
        for file, width in ((self.clinic / "Dry.png", 1), (self.icons / "crate.png", 192)):
            original = file.read_bytes()
            pixels = bytes((width * 4 + 1) * width)
            for label, chunks in (
                ("no image", b""),
                ("empty image", chunk(b"IDAT", b"")),
                ("damaged stream", chunk(b"IDAT", zlib.compress(pixels)[:-2])),
                ("short raster", chunk(b"IDAT", zlib.compress(pixels[:-1]))),
                ("long raster", chunk(b"IDAT", zlib.compress(pixels + b"x"))),
                ("invalid row", chunk(b"IDAT", zlib.compress(b"\x05" + pixels[1:]))),
                ("bad checksum", chunk(b"IDAT", zlib.compress(pixels))[:-1] + b"\x00"),
            ):
                with self.subTest(file=file.name, case=label):
                    file.write_bytes(png(width, width, chunks=chunks))
                    self.reject(file.name)
                    file.write_bytes(original)

    def test_missing_kit_files_fail_before_launch(self):
        for file in (self.book, self.clinic / "boot.pcm", self.clinic / "Dry.png", self.icons / "plate.png"):
            with self.subTest(file=file.name):
                original = file.read_bytes()
                file.unlink()
                self.reject(file.name)
                file.write_bytes(original)

    def test_invalid_page_and_duplicate_in_place_of_required_page_fail(self):
        self.book.write_text("\n".join(self.pages + ["Extra|Title|"]), encoding="utf-8")
        self.reject("Book.txt")
        self.book.write_text("\n".join(self.pages[:-1] + [self.pages[0]]), encoding="utf-8")
        self.reject("Dock")

    def test_inconsistent_cue_image_and_icon_fail(self):
        for file, bad in ((self.clinic / "boot.pcm", b"odd"),
                          (self.clinic / "Dry.png", png(2049, 1)),
                          (self.clinic / "Flow.png", png(1, 1)[:-12]),
                          (self.icons / "crate.png", png(192, 191))):
            with self.subTest(file=file.name):
                original = file.read_bytes()
                file.write_bytes(bad)
                self.reject(file.name)
                file.write_bytes(original)
