"""Verify the locally produced development candidate. This never approves a depot revision."""
from __future__ import annotations

import json
from pathlib import Path
import re
import struct
import sys
import zlib

from build_info import digest

ROOT = Path(__file__).resolve().parents[1]
PNG_IHDR = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR"
PNG_END = bytes.fromhex("0000000049454e44ae426082")


def verify(root: Path = ROOT) -> dict:
    where = root / "Local/Intake"
    pack = where / "Intake.wlp"
    receipt = where / "Intake.json"
    if not receipt.is_file() or not pack.is_file():
        raise ValueError("Restore the private yard in Local/Intake. See Docs/Assets.md.")
    if receipt.stat().st_size > 65536 or not 20 <= pack.stat().st_size <= 384 * 1024**2:
        raise ValueError("Unexpected kit size")
    record = json.loads(receipt.read_text(encoding="utf-8"))
    layout = (root / "Source/Weirline/Rules/WeirlineSite.h").read_text(encoding="utf-8")
    key = re.search(r"\bSiteLayout = 0x([a-f0-9]{8})u;", layout)
    with pack.open("rb") as stream:
        magic, code, images, count, lights = struct.unpack("<4s4I", stream.read(20))
    if (magic != b"WLY2" or images != 9 or not 2 <= count <= 96 or lights > 64 or not key or
            key[1] != f"{code:08x}" or not isinstance(record, dict) or
            record.get("layout") != key[1] or record.get("status") != "candidate" or
            record.get("format") != "WLY2" or record.get("bytes") != pack.stat().st_size or
            record.get("sha256") != digest(pack)):
        raise ValueError("Kit does not match this yard and its build receipt")
    return {"layout": key[1], "layers": count, "lamps": lights, "bytes": record["bytes"],
            "sha256": record["sha256"]}


def verify_lock(layout: str, root: Path = ROOT) -> dict:
    where = root / "Local/Sluice"
    pack = where / "Sluice.wlx"
    receipt = where / "Sluice.json"
    if not receipt.is_file() or not pack.is_file():
        raise ValueError("Restore the private trial in Local/Sluice. See Docs/Assets.md.")
    size = pack.stat().st_size
    if receipt.stat().st_size > 65536 or not 16 + 4*(1152*960 + 576*576) + 44*1924 <= size <= 16*1024**2:
        raise ValueError("Unexpected crossing kit size")
    record = json.loads(receipt.read_text(encoding="utf-8"))
    with pack.open("rb") as stream:
        magic, code, rate, count = struct.unpack("<4sIII", stream.read(16))
    expected = {"status": "candidate", "layout": layout, "format": "WLS1", "bytes": size,
                "sha256": digest(pack), "poses": 30, "flashes": 36, "takes": 44}
    if (magic, f"{code:08x}", rate, count) != (b"WLS1", layout, 48000, 44) or expected != record:
        raise ValueError("Check the crossing receipt and the matching yard")
    return expected


def verify_station(layout: str, root: Path = ROOT) -> dict:
    where = root / "Local/Station"
    pack, receipt = where / "Station.wlr", where / "Station.json"
    if not receipt.is_file() or not pack.is_file():
        raise ValueError("Restore the private station in Local/Station. See Docs/Assets.md.")
    size = 16 + 4*(1536*1024 + 512*128) + 18*57600*2
    if receipt.stat().st_size > 65536 or pack.stat().st_size != size:
        raise ValueError("Unexpected station kit size")
    record = json.loads(receipt.read_text(encoding="utf-8"))
    with pack.open("rb") as stream:
        magic, code, rate, count = struct.unpack("<4sIII", stream.read(16))
    expected = {"status": "candidate", "layout": layout, "format": "WLR1", "bytes": size,
                "sha256": digest(pack), "poses": 96, "objects": 4, "takes": 18}
    if (magic, f"{code:08x}", rate, count) != (b"WLR1", layout, 48000, 18) or expected != record:
        raise ValueError("Check the station receipt and the matching yard")
    return expected


def verify_cargo(root: Path = ROOT) -> dict:
    where = root / "Local/Round/Cargo"
    receipt = where / "cargo.json"
    shapes = {"Haul.png": (3456,960), "Core.png": (192,192)}
    if not receipt.is_file() or receipt.stat().st_size > 1024:
        raise ValueError("Restore the private cargo kit in Local/Round/Cargo.")
    record = json.loads(receipt.read_text(encoding="utf-8"))
    if not isinstance(record,dict) or record.keys() != shapes.keys():
        raise ValueError("Unexpected cargo receipt")
    for name,(width,height) in shapes.items():
        file = where / name
        if not file.is_file() or not 33 < file.stat().st_size <= width*height*5:
            raise ValueError(f"Unexpected size of {name}")
        header = PNG_IHDR + struct.pack(">IIBBBBB",width,height,8,6,0,0,0)
        with file.open("rb") as source:
            if source.read(len(header)) != header or digest(file) != record[name]:
                raise ValueError(f"Check the layout and receipt for {name}")
    return record


def _png_rows(width, height, bits, interlace):
    # Adam7 sends seven smaller images, each with a filter byte on every row.
    passes = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
              (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)) if interlace else ((0, 0, 1, 1),)
    for x, y, dx, dy in passes:
        columns = len(range(x, width, dx))
        if columns:
            for _ in range(y, height, dy):
                yield 1 + (columns * bits + 7) // 8


def _png_raster(data, rows, color, depth):
    compressed = bytearray()
    palette = image = finished = False
    offset = 8
    while offset < len(data) - len(PNG_END):
        size = int.from_bytes(data[offset:offset + 4], "big")
        end = offset + 8 + size
        if end + 4 > len(data) - len(PNG_END):
            return False
        if zlib.crc32(data[offset + 4:end]) != int.from_bytes(data[end:end + 4], "big"):
            return False
        kind = data[offset + 4:offset + 8]
        if kind == b"PLTE":
            if palette or image or color in (0, 4) or not 3 <= size <= 768 or size % 3:
                return False
            if color == 3 and size // 3 > 1 << depth:
                return False
            palette = True
        elif kind == b"IDAT":
            if finished or (color == 3 and not palette):
                return False
            image = True
            compressed.extend(data[offset + 8:end])
        elif offset != 8:
            if not (kind[0] & 32):  # Unknown or repeated critical chunk.
                return False
            finished = image
        offset = end + 4
    expected = sum(rows)
    stream = zlib.decompressobj()
    try:
        pixels = stream.decompress(compressed, expected + 1)
    except zlib.error:
        return False
    if not stream.eof or stream.unused_data or len(pixels) != expected:
        return False
    offset = 0
    for size in rows:
        if pixels[offset] > 4:
            return False
        offset += size
    return True


def _verify_round_image(file: Path, limit: int, *, icon: bool = False) -> None:
    if not file.is_file() or not 45 <= file.stat().st_size <= limit:
        raise ValueError(f"Missing or unexpected size of {file}. See Docs/Assets.md.")
    data = file.read_bytes()
    if not data.startswith(PNG_IHDR) or not data.endswith(PNG_END):
        raise ValueError(f"Incomplete or invalid PNG in {file}. See Docs/Assets.md.")
    width, height, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", data[16:29])
    depths = {0: (1, 2, 4, 8, 16), 2: (8, 16), 3: (1, 2, 4, 8), 4: (8, 16), 6: (8, 16)}
    if (not 1 <= width <= 2048 or not 1 <= height <= 2048 or depth not in depths.get(color, ())
            or compression != 0 or filtering != 0 or interlace not in (0, 1)):
        raise ValueError(f"Unexpected PNG header in {file}. See Docs/Assets.md.")
    if icon and (width, height, color) != (192, 192, 6):
        raise ValueError(f"Expected a 192 × 192 RGBA icon in {file}. See Docs/Assets.md.")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color]
    rows = list(_png_rows(width, height, depth * channels, interlace))
    if not _png_raster(data, rows, color, depth):
        raise ValueError(f"Invalid image data in {file}. See Docs/Assets.md.")


def verify_salvage(root: Path = ROOT) -> None:
    clinic = root / "Local/Round"
    book = clinic / "Book.txt"
    if not book.is_file():
        raise ValueError("Restore Local/Round/Book.txt. See Docs/Assets.md.")
    data = book.read_bytes()
    encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
    pages = set()
    for line_number, line in enumerate(data.decode(encoding, errors="replace").splitlines(), 1):
        fields = line.split("|")
        if (len(fields) != 3 or not all(fields) or len(fields[1].encode("utf-16-le")) > 2 * 25
                or len(fields[2].encode("utf-16-le")) > 2 * 180):
            raise ValueError(f"Invalid page at Local/Round/Book.txt line {line_number}. See Docs/Assets.md.")
        pages.add(fields[0].lower())
    required = ("Arrival Off On Full Tag Easy Tight Sign Signed Lock Morning Read Mismatch Listen Drunk "
                "Untouched Pipe Cup FoundPipe FoundCup Reserve Audit Taps Cot Desk Dock")
    missing = [key for key in required.split() if key.lower() not in pages]
    if missing:
        raise ValueError(f"Missing pages in Local/Round/Book.txt: {', '.join(missing)}. See Docs/Assets.md.")

    for cue in "prime fill cap tally latch paper cup boot".split():
        file = clinic / f"{cue}.pcm"
        size = file.stat().st_size if file.is_file() else 0
        if not 2 <= size <= 960000 or size % 2:
            raise ValueError(f"Missing or invalid PCM size for {file}. See Docs/Assets.md.")
    images = "Dry Flow Rise Book New Beds Off On porter flask tight loose drunk key tag cup"
    for image in images.split():
        _verify_round_image(clinic / f"{image}.png", 6500000)
    for icon in ("crate", "filter", "plate"):
        _verify_round_image(root / "Local/Salvage" / f"{icon}.png", 500000, icon=True)


def confirm(root: Path, candidate: dict, rows: list[str]):
    runtime = "WL art layout={layout} layers={layers} lamps={lamps} bytes={bytes}".format(**candidate)
    if [r.split("WL art ", 1)[1] for r in rows if "WL art " in r] != [runtime[7:]]:
        raise ValueError("Missing or unexpected art in the running process")
    if verify(root) != candidate:
        raise ValueError("Candidate changed while the game was running")


if __name__ == "__main__":
    try:
        print(json.dumps(verify()))
    except (ValueError, OSError) as exc:
        sys.exit(str(exc))
