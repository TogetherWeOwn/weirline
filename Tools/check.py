"""Run the fast, offline part of the project contract on a clean checkout."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from history import replay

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


def rules(sanitize: bool, trace: Path | None = None, tests: bool = True,
          field_kit: Path | None = None, lock_kit: Path | None = None,
          station_kit: Path | None = None, station_trace: Path | None = None) -> int:
    sources = [ROOT / "Tests/RunTests.cpp", ROOT / "Tests/Playback.cpp", RULES / "Run.cpp"]
    with tempfile.TemporaryDirectory(prefix="weirline-") as work:
        env = os.environ.copy()
        exe = Path(work) / "rules.exe"
        if os.name == "nt":
            if sanitize:
                raise SystemExit("Use GCC or Clang on Linux for --sanitize.")
            env = msvc_environment()
            cl = shutil.which("cl.exe", path=env["PATH"])
            args = [cl, "/nologo", "/W4", "/WX", "/permissive-", "/EHsc", "/std:c++20",
                    "/utf-8", "/I" + str(RULES)]
        else:
            cxx = os.environ.get("CXX", "c++")
            args = [cxx, "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wpedantic",
                    "-I", RULES]
            if sanitize:
                args.extend(["-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                             "-fno-sanitize-recover=all"])

        def compile_program(binary, files):
            output = ["/Fe:" + str(binary)] if os.name == "nt" else ["-o", binary]
            subprocess.run([*args, *files, *output], cwd=work, env=env, check=True)

        if tests or trace is not None:
            compile_program(exe, sources)
        if tests or station_trace is not None:
            incident = Path(work) / "incident.exe"
            compile_program(incident, [ROOT / "Tests/StationPlayback.cpp", RULES / "Recovery.cpp",
                                      RULES / "Run.cpp"])
            if tests:
                subprocess.run([sys.executable, "-B", "Tests/StationPlaybackChecks.py", incident], cwd=ROOT, check=True)
        if tests:
            controls = Path(work) / "controls.exe"
            compile_program(controls, [ROOT / "Tests/ControlChecks.cpp", RULES / "Controls.cpp"])
            subprocess.run([controls], cwd=work, env=env, check=True)
            depot = Path(work) / "depot.exe"
            compile_program(depot, [ROOT / "Tests/DepotChecks.cpp", RULES / "Depot.cpp", RULES / "Run.cpp"])
            subprocess.run([depot], cwd=work, env=env, check=True)
            ward = Path(work) / "round.exe"
            compile_program(ward, [ROOT / "Tests/RoundChecks.cpp", RULES / "Round.cpp", RULES / "Run.cpp"])
            subprocess.run([ward], cwd=work, env=env, check=True)
            rescue = Path(work) / "rescue.exe"
            compile_program(rescue, [ROOT / "Tests/RecoveryChecks.cpp", RULES / "Recovery.cpp",
                                     RULES / "Run.cpp"])
            subprocess.run([rescue], cwd=work, env=env, check=True)
            station = Path(work) / "station.exe"
            compile_program(station, [ROOT / "Tests/StationChecks.cpp", RULES / "StationKit.cpp",
                                      RULES / "LockKit.cpp"])
            subprocess.run([station], cwd=work, env=env, check=True)
            if station_kit:
                subprocess.run([station, station_kit.resolve()], cwd=work, env=env, check=True)
            crossing = Path(work) / "crossing.exe"
            compile_program(crossing, [ROOT / "Tests/CrossingChecks.cpp", RULES / "Crossing.cpp",
                                       RULES / "Run.cpp"])
            subprocess.run([crossing], cwd=work, env=env, check=True)
            bank = Path(work) / "lock.exe"
            compile_program(bank, [ROOT / "Tests/LockKitChecks.cpp", RULES / "LockKit.cpp"])
            subprocess.run([bank], cwd=work, env=env, check=True)
            if lock_kit:
                subprocess.run([bank, lock_kit.resolve()], cwd=work, env=env, check=True)
            reader = Path(work) / "field-kit.exe"
            compile_program(reader, [ROOT / "Tests/FieldKitChecks.cpp", RULES / "FieldKit.cpp"])
            subprocess.run([reader], cwd=work, env=env, check=True)
            if field_kit:
                subprocess.run([reader, field_kit.resolve()], cwd=work, env=env, check=True)
            effects = Path(work) / "foley.exe"
            compile_program(effects, [ROOT / "Tests/SoundChecks.cpp", RULES / "Soundscape.cpp"])
            subprocess.run([effects], cwd=work, env=env, check=True)
            subprocess.run([exe], cwd=work, env=env, check=True)
            subprocess.run([sys.executable, "-B", "Tests/PlaybackChecks.py", exe], cwd=ROOT, check=True)
            subprocess.run([sys.executable, "-B", "-m", "unittest", "discover", "-s", "Tests",
                            "-p", "test_*.py", "-v"], cwd=ROOT, check=True)
        if station_trace is not None:
            from station_record import replay_station
            with station_trace.open(encoding="utf-8-sig", errors="replace") as stream:
                return replay_station(incident, stream, env)
        if trace is not None:
            with trace.open(encoding="utf-8-sig", errors="replace") as stream:
                return replay(exe, stream, env)
        return 0


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="enable address and UB checks")
    parser.add_argument("--trace", type=Path, help="replay a private host log with these rules")
    parser.add_argument("--field-kit", type=Path, help="check a private yard with the game's own reader")
    parser.add_argument("--lock-kit", type=Path, help="check the optional crossing kit and sound bank")
    parser.add_argument("--station-kit", type=Path, help="check the relief station kit and voice layers")
    parser.add_argument("--station-trace", type=Path, help="replay a combined motor and incident record")
    opts = parser.parse_args()
    if opts.trace is not None and opts.station_trace is not None:
        parser.error("Choose one history at a time")
    rules(opts.sanitize, opts.trace, field_kit=opts.field_kit, lock_kit=opts.lock_kit,
          station_kit=opts.station_kit, station_trace=opts.station_trace)


if __name__ == "__main__":
    main()
