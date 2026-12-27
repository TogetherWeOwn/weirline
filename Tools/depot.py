"""Materialize only the private objects selected by the project's pinned manifest."""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import hashlib
import json
from pathlib import Path
import re
import shutil
import stat
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PIN = "439e2bbbf43a7c22fdddad0cabeb97fc2bcd9c0ffe698424efe2e8ba8af2a4f2"
DIGEST = re.compile("[0-9a-f]{64}")
LIMIT = 4 * 1024 * 1024


def expect(ok, explanation):
    if not ok:
        raise ValueError(explanation)


def unique(pairs):
    values = {}
    for key, value in pairs:
        expect(key not in values, "duplicate JSON key")
        values[key] = value
    return values


def safe_name(name):
    return (isinstance(name, str) and re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,62}", name)
            and not re.fullmatch(r"con|prn|aux|nul|com\d|lpt\d", name))


def entries(raw: bytes, pin: str):
    expect(len(raw) <= LIMIT, "oversize manifest")
    expect(hashlib.sha256(raw).hexdigest() == pin, "manifest hash mismatch")
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    expect(isinstance(doc, dict) and set(doc) == {"schema", "project", "channel", "assets"},
           "invalid manifest fields")
    expect(type(doc["schema"]) is int and doc["schema"] == 1 and
           doc["project"] == "Weirline" and doc["channel"] == "prototype", "wrong project or schema")
    expect(isinstance(doc["assets"], list), "assets must be a list")
    files = {}
    for item in doc["assets"]:
        expect(isinstance(item, dict) and set(item) ==
               {"id", "kind", "format", "sha256", "size", "rights", "approval"}, "invalid entry fields")
        expect(safe_name(item["id"]) and isinstance(item["approval"], str) and
               re.fullmatch(r"decision-[0-9a-f]{16}", item["approval"]), "invalid id or missing approval")
        expect(item["rights"] in ("original", "licensed"), "unconfirmed rights")
        expect(item["kind"] in ("source", "import"), "invalid role")
        expect(item["format"] in ("blend", "glb", "fbx", "png", "exr", "wav", "tga", "uasset", "umap"),
               "unsupported asset format")
        expect(type(item["size"]) is int and 0 < item["size"] <= 8 * 2**30, "invalid asset size")
        expect(isinstance(item["sha256"], str) and DIGEST.fullmatch(item["sha256"]), "invalid digest")
        path = Path(item["kind"]) / (item["id"] + "." + item["format"])
        expect(path not in files, "duplicate output")
        files[path] = item
    return files


def decisions(items):
    groups = {}
    for rel, item in items.items():
        name = item["approval"]
        groups.setdefault(name, {})[rel.as_posix()] = {
            field: item[field] for field in ("size", "sha256", "rights")
        }
    for name, files in groups.items():
        yield Path("decisions") / (name + ".json"), name, files


def check_decision(raw: bytes, name: str, expected: dict):
    expect(len(raw) <= LIMIT, "oversize decision")
    record = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    expect(isinstance(record, dict) and set(record) ==
           {"schema", "project", "channel", "approval", "status", "files"}, "invalid decision fields")
    expect(type(record["schema"]) is int and record["schema"] == 1 and
           record["project"] == "Weirline" and record["channel"] == "prototype" and
           record["status"] == "approved" and record["approval"] == name, "no matching game decision")
    files = record["files"]
    expect(isinstance(files, dict) and files == expected and
           all(type(row["size"]) is int for row in files.values()), "unapproved file revision")


def linked(path: Path):
    info = path.lstat()
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, "st_file_attributes", 0) & 0x400)


@contextmanager
def source(key: str, mirror: Path | None, remote: str | None):
    if mirror is not None:
        path = mirror / key
        expect(not linked(path) and path.is_file() and path.resolve().is_relative_to(mirror.resolve()),
               "unsafe mirror object")
        with path.open("rb") as stream:
            yield stream
    else:
        expect(remote and re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]*:[a-z0-9][a-z0-9.-]+", remote),
               "supply a configured rclone name and bucket")
        with sp.Popen(["rclone", "cat", remote + "/" + key], stdout=sp.PIPE, stderr=sp.DEVNULL,
                      stdin=sp.DEVNULL) as reader:
            try:
                yield reader.stdout
                expect(reader.wait(timeout=30) == 0, "private object read failed")
            finally:
                if reader.poll() is None:
                    reader.kill()


def verify(folder: Path, pin: str):
    expect(not linked(folder) and folder.is_dir(), "invalid cache folder")
    index = folder / "manifest.json"
    expect(not linked(index) and index.is_file() and index.stat().st_size <= LIMIT, "invalid cached manifest")
    items = entries(index.read_bytes(), pin)
    records = {rel: (name, files) for rel, name, files in decisions(items)}
    seen = set()
    for path in folder.rglob("*"):
        expect(not linked(path), "link in cache")
        if path == index or path.is_dir():
            continue
        rel = path.relative_to(folder)
        if rel in records:
            expect(path.is_file() and path.stat().st_size <= LIMIT, "invalid cached decision")
            check_decision(path.read_bytes(), *records.pop(rel))
            continue
        expect(path.is_file() and rel in items, "unexpected file in depot")
        digest, size = items[rel]["sha256"], items[rel]["size"]
        expect(path.stat().st_size == size, "cached size mismatch")
        with path.open("rb") as stream:
            expect(hashlib.file_digest(stream, "sha256").hexdigest() == digest, "cached hash mismatch")
        seen.add(rel)
    expect(not records, "missing game decision")
    expect(seen == set(items), "missing asset")
    return len(items)


def materialize(cache: Path, pin: str, *, mirror=None, remote=None):
    expect(DIGEST.fullmatch(pin), "invalid pin")
    cache.mkdir(parents=True, exist_ok=True)
    expect(not linked(cache), "invalid cache root")
    target = cache / pin
    if target.exists() or target.is_symlink():
        return verify(target, pin)
    with source(f"manifests/{pin}.json", mirror, remote) as stream:
        raw = stream.read(LIMIT + 1)
        expect(len(raw) <= LIMIT, "oversize manifest")
    items = entries(raw, pin)
    needed = sum(item["size"] for item in items.values())
    expect(shutil.disk_usage(cache).free > needed + LIMIT, "not enough disk space")
    with tempfile.TemporaryDirectory(prefix="fetch-", dir=cache) as tmp:
        stage = Path(tmp) / "ready"
        stage.mkdir()
        (stage / "manifest.json").write_bytes(raw)
        for rel, name, files in decisions(items):
            with source(rel.as_posix(), mirror, remote) as stream:
                record = stream.read(LIMIT + 1)
            check_decision(record, name, files)
            (stage / rel.parent).mkdir(exist_ok=True)
            (stage / rel).write_bytes(record)
        for rel, item in items.items():
            digest, size = item["sha256"], item["size"]
            dest = stage / rel
            dest.parent.mkdir(exist_ok=True)
            with source("blobs/" + digest, mirror, remote) as stream, dest.open("xb") as out:
                total = 0
                while chunk := stream.read(1024 * 1024):
                    total += len(chunk)
                    expect(total <= size, "oversize asset")
                    out.write(chunk)
        verify(stage, pin)
        try:
            stage.rename(target)
        except OSError:
            if not target.is_dir():
                raise
    return verify(target, pin)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source_type = parser.add_mutually_exclusive_group(required=True)
    source_type.add_argument("--mirror", type=Path, help="directory with manifests/ and blobs/")
    source_type.add_argument("--remote", help="read-only rclone profile:bucket")
    source_type.add_argument("--verify", action="store_true", help="check the local cache only")
    args = parser.parse_args()
    base = ROOT / "Local"
    base.mkdir(exist_ok=True)
    expect(not linked(base), "Local cannot be a link")
    cache = base / "Depot"
    if args.verify:
        expect(not linked(cache), "invalid cache root")
        count = verify(cache / PIN, PIN)
    else:
        count = materialize(cache, PIN, mirror=args.mirror, remote=args.remote)
    print(f"Verified {count} asset files in {cache / PIN}")


if __name__ == "__main__":
    main()
