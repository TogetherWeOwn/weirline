"""Verify the locally produced development candidate. This never approves a depot revision."""
from __future__ import annotations

import json
from pathlib import Path
import re
import struct
import sys

from build_info import digest

ROOT = Path(__file__).resolve().parents[1]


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
        header = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" + struct.pack(">IIBBBBB",width,height,8,6,0,0,0)
        with file.open("rb") as source:
            if source.read(len(header)) != header or digest(file) != record[name]:
                raise ValueError(f"Check the layout and receipt for {name}")
    return record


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
