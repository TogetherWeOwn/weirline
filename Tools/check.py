"""Run the fast, offline part of the project contract on a clean checkout."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
RULES = ROOT / "Source" / "Weirline" / "Rules"


def msvc_environment() -> dict[str, str]:
    base = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    locator = Path(base) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not locator.is_file():
        raise SystemExit("Install Visual Studio C++ Build Tools, then run this check again.")
    entries = subprocess.check_output(
        [locator, "-products", "*", "-property", "installationPath", "-utf8"],
        encoding="utf-8",
    ).splitlines()
    for entry in entries:
        home = Path(entry)
        setup = home / "Common7/Tools/VsDevCmd.bat"
        compilers = list((home / "VC/Tools/MSVC").glob("*/bin/Hostx64/x64/cl.exe"))
        if not setup.is_file() or not compilers:
            continue
        prefer = " -vcvars_ver=14.50" if any(p.parents[3].name.startswith("14.50.") for p in compilers) else ""
        cmd = f'call "{setup}" -no_logo -host_arch=x64 -arch=x64{prefer} >nul && set'
        with tempfile.TemporaryDirectory() as work:
            script = Path(work) / "environment.cmd"
            script.write_text("@echo off\n" + cmd + "\n", encoding="mbcs")
            output = subprocess.check_output(["cmd.exe", "/d", "/u", "/c", script], cwd=work)
        env = {}
        for line in output.decode("utf-16le").splitlines():
            key, eq, value = line.partition("=")
            if eq and key:
                env[key.upper()] = value
        if shutil.which("cl.exe", path=env.get("PATH", "")):
            return env
    raise SystemExit("No x64 MSVC toolchain found.")


def run(sanitize: bool, names: list[str]):
    windows = os.name == "nt"
    env = msvc_environment() if windows else os.environ.copy()
    if windows:
        if sanitize:
            raise SystemExit("Use GCC or Clang on Linux for --sanitize.")
        compiler = [shutil.which("cl.exe", path=env["PATH"]), "/nologo", "/W4", "/WX",
                    "/permissive-", "/EHsc", "/std:c++20", "/utf-8", "/I" + str(RULES)]
    else:
        compiler = [env.get("CXX", "c++"), "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-Wpedantic", "-I", RULES]
        if sanitize:
            compiler.extend(["-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                             "-fno-sanitize-recover=all"])
    sources = sorted(RULES.glob("*.cpp"))
    objects = [src.stem + (".obj" if windows else ".o") for src in sources]
    tests = {p.stem: p for p in (ROOT / "Tests").glob("*.cpp")}
    if not sources or not tests:
        raise SystemExit("Missing game rules or tests")
    if set(names) - tests.keys():
        raise SystemExit("Choose from " + ", ".join(sorted(tests)))
    with tempfile.TemporaryDirectory(prefix="weirline-") as work:
        def execute(command):
            subprocess.run(command, cwd=work, env=env, check=True)
        execute([*compiler, "/c" if windows else "-c", *sources])
        for name in names or sorted(tests):
            print("Checking", name, flush=True)
            out = Path(work) / (name + ".exe")
            target = ["/Fe:" + str(out)] if windows else ["-o", out]
            execute([*compiler, tests[name], *objects, *target])
            execute([out])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="enable address and UB checks")
    parser.add_argument("names", nargs="*", help="test names without file extensions, default all")
    args = parser.parse_args()
    run(args.sanitize, args.names)
