from __future__ import annotations

import hashlib
import json
from pathlib import Path
import tempfile


def digest(path: Path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def sources(root: Path):
    files = [root / "Weirline.uproject"]
    files.extend(p for p in (root / "Source").rglob("*") if p.is_file())
    files.extend((root / "Config").glob("Default*.ini"))
    values = {p.relative_to(root).as_posix(): digest(p) for p in files}
    return hashlib.sha256(json.dumps(values, sort_keys=True).encode()).hexdigest()


def snapshot(root: Path, ue: Path, revision: str):
    products = [ue / "Engine/Binaries/Win64" / name for name in
                ("ShaderCompileWorker.exe", "UnrealEditor-Cmd.exe", "UnrealEditor.exe")]
    products.append(root / "Binaries/Win64/UnrealEditor-Weirline.dll")
    missing = [file.name for file in products if not file.is_file() or file.stat().st_size == 0]
    if missing:
        raise RuntimeError(f"Missing build products {missing}. Run Tools/dev.py build.")
    return {"engine": revision, "inputs": sources(root),
            "products": {file.name: digest(file) for file in products}}


def record(root: Path, ue: Path, revision: str, initial: str):
    info = snapshot(root, ue, revision)
    if initial != info["inputs"]:
        raise RuntimeError("Inputs changed during compilation. Run Tools/dev.py build again.")
    directory = root / "Saved" / "Proof"
    directory.mkdir(parents=True, exist_ok=True)
    # Windows keeps the file's ACL on rename. Inherit from Proof so a build
    # made with elevation is readable by the normal game launcher.
    pending = tempfile.NamedTemporaryFile(dir=directory, mode="w", encoding="utf-8", delete=False)
    path = Path(pending.name)
    try:
        with pending:
            pending.write(json.dumps(info, indent=2) + "\n")
        path.replace(directory / "build.json")
    finally:
        path.unlink(missing_ok=True)


def verified(root: Path, ue: Path, revision: str):
    current = snapshot(root, ue, revision)
    file = root / "Saved/Proof/build.json"
    if not file.is_file() or json.loads(file.read_text(encoding="utf-8")) != current:
        raise RuntimeError("Unverified or changed editor build. Run Tools/dev.py build.")
    return current

def binary(root: Path, target: str, revision: str):
    product = root / "Binaries/Win64" / (target + ".exe")
    receipt = json.loads(product.with_suffix(".target").read_text(encoding="utf-8-sig"))
    if receipt["TargetName"] != target or receipt["Configuration"] != "Development" or not product.stat().st_size:
        raise RuntimeError(f"Wrong executable for {target}.")
    return {"target": target, "engine": revision, "inputs": sources(root), "executable": digest(product)}


def record_binary(root: Path, kind: str, target: str, initial: str, revision: str):
    info = binary(root, target, revision)
    if info["inputs"] != initial:
        raise RuntimeError(f"Inputs changed while building {kind}. Build it again.")
    directory = root / "Saved/Proof"
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=directory, mode="w", encoding="utf-8", delete=False) as pending:
        pending.write(json.dumps(info, indent=2) + "\n")
    Path(pending.name).replace(directory / (kind + ".json"))


def verified_binary(root: Path, kind: str, target: str, revision: str):
    actual = binary(root, target, revision)
    path = root / "Saved/Proof" / (kind + ".json")
    if not path.is_file() or actual != json.loads(path.read_text(encoding="utf-8")):
        raise RuntimeError(f"Run Tools/dev.py build --target {kind} for the current source.")
    return actual
