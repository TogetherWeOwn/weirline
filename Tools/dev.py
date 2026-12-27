"""Windows development commands. Use Python 3.11+ with a separate 5.9 source checkout."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
import xml.etree.ElementTree as ET

import build_info

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "Weirline.uproject"
REVISION = "3eff67728f3af055923319b71972e86b39cc77bd"
ENTRY = "/Engine/Maps/Entry"
TARGETS = {"editor": "WeirlineEditor", "game": "Weirline", "server": "WeirlineServer",
           "client": "WeirlineClient"}
ENGINE_SCRIPT = Path("Engine/Build/BatchFiles/Build.bat")
SDK = Path("Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe")
GIT_DEPS = Path("Engine/Binaries/DotNET/GitDependencies/win-x64/GitDependencies.exe")
TURNKEY_IOS = "Engine/Source/Programs/AutomationTool/IOS"


def sync_filters(ue: Path) -> list[str]:
    # Turnkey compiles the iOS automation module even on Windows. Its two
    # embedded icons disappear with a blanket --exclude=IOS.
    excluded = {"Linux", "LinuxArm64", "Mac", "Android", "TVOS",
                f"/{TURNKEY_IOS}/Resources/SourceArt"}
    for _, node in ET.iterparse(ue / "Engine/Build/Commit.gitdeps.xml"):
        if node.tag == "File":
            match = re.match(r"^.*?/IOS(?=/)", node.attrib["Name"], re.IGNORECASE)
            if match and match[0] != TURNKEY_IOS:
                excluded.add("/" + match[0])
        node.clear()
    return ["--exclude=" + folder for folder in sorted(excluded)]


def build_env(jobs: int) -> dict[str, str]:
    env = dict(os.environ)
    drive = env.get("SYSTEMDRIVE", "C:")
    for key, base in (("PROGRAMFILES", "Program Files"), ("PROGRAMFILES(X86)", "Program Files (x86)")):
        env.setdefault(key, str(Path(drive + "\\") / base))
        env.setdefault("COMMON" + key, str(Path(env[key]) / "Common Files"))
    env.setdefault("PROGRAMW6432", env["PROGRAMFILES"])
    env.setdefault("COMMONPROGRAMW6432", env["COMMONPROGRAMFILES"])
    env.setdefault("ALLUSERSPROFILE", env.get("PROGRAMDATA", drive + "\\ProgramData"))
    env.setdefault("PROCESSOR_ARCHITECTURE", "AMD64")
    env.setdefault("OS", "Windows_NT")
    env.update(DOTNET_CLI_TELEMETRY_OPTOUT="1", DOTNET_NOLOGO="1",
               DOTNET_PROCESSOR_COUNT=str(jobs), MSBUILDDISABLENODEREUSE="1")
    if env.get("WL_NUGET_ORG") == "1":
        env["RestoreSources"] = "https://api.nuget.org/v3/index.json"
    return env


def engine_root() -> Path:
    base = Path(os.environ.get("UE_ROOT", ROOT.parent / "UE59")).resolve()
    if base.is_relative_to(ROOT) or ROOT.is_relative_to(base):
        raise SystemExit("Keep the engine and game in separate folders.")
    if not (base / ENGINE_SCRIPT).is_file():
        raise SystemExit("Set UE_ROOT to the root of the 5.9.0 engine source checkout.")
    head = sp.check_output(["git", "-C", base, "rev-parse", "HEAD"], text=True).strip()
    if head != REVISION:
        raise SystemExit(f"Unexpected engine commit {head}. Expected {REVISION}.")
    return base


def doctor(ue: Path, env: dict[str, str]) -> None:
    failures = []

    def record(label, ok):
        print(("OK   " if ok else "MISS ") + label)
        if not ok:
            failures.append(label)

    print("Source", REVISION, "on", ue.drive)
    record("64-bit Python 3.11+", sys.version_info >= (3, 11) and sys.maxsize > 2**32)
    record("Git LFS", shutil.which("git-lfs") is not None)
    record("Built-in map", (ue / "Engine/Content/Maps/Entry.umap").is_file())
    record("Engine dependency manager", (ue / GIT_DEPS).is_file())
    record("AutomationTool icons (run sync if missing)", all(
        (ue / TURNKEY_IOS / "Resources" / name).is_file() for name in ("GreenCheck.png", "GreyCheck.png")))
    sdk = ue / SDK
    record("Bundled .NET SDK", sdk.is_file() and "10.0." in sp.check_output(
        [sdk, "--list-sdks"], env=env, text=True))
    if sdk.is_file():
        project = ue / "Engine/Source/Programs/UnrealBuildTool/UnrealBuildTool.csproj"
        source = sp.check_output([sdk, "msbuild", project, "-getProperty:RestoreSources"],
                                 cwd=ue, env=env, text=True).strip()
        if env.get("WL_NUGET_ORG") == "1":
            record("Explicit package source", source == "https://api.nuget.org/v3/index.json")
        elif not source:
            result = sp.run([sdk, "nuget", "list", "source", "--format", "Short"],
                            cwd=project.parent, capture_output=True, env=env, text=True)
            record("Package source configured", result.returncode == 0 and
                   any(s.startswith("E ") for s in result.stdout.splitlines()))
    x86 = Path(env["PROGRAMFILES(X86)"])
    locator = x86 / "Microsoft Visual Studio/Installer/vswhere.exe"
    instances = []
    if locator.is_file():
        instances = sp.check_output([locator, "-products", "*", "-property", "installationPath",
                                     "-utf8"], env=env, encoding="utf-8").splitlines()
    toolsets = [tool for home in instances for tool in (Path(home) / "VC/Tools/MSVC").glob("14.50.*")]
    found = False
    for tool in toolsets:
        cl = tool / "bin/Hostx64/x64/cl.exe"
        if not cl.is_file() or not (tool / "atlmfc/include/atlbase.h").is_file():
            continue
        banner = sp.run([cl], env=env, capture_output=True).stderr
        version = re.search(rb"19\.50\.(\d+)", banner)
        if version and int(version[1]) >= 35723:
            print("Toolset", tool.name, "compiler", version[0].decode())
            found = True
            break
    record("Supported x64 C++ compiler and ATL", found)
    for name in ("Windows Kits/10/bin/10.0.26100.0/x64/rc.exe",
                 "Windows Kits/NETFXSDK/4.8/Include/um/mscoree.h",
                 "Reference Assemblies/Microsoft/Framework/.NETFramework/v4.8/mscorlib.dll"):
        record(name, (x86 / name).is_file())
    for name in ("vcruntime140_1.dll", "GameInput.dll"):
        record(name, (Path(env["SYSTEMROOT"]) / "System32" / name).is_file())
    record("Project descriptor", json.loads(PROJECT.read_text())["Modules"][0]["Name"] == "Weirline")
    print("Free disk in GiB", int(shutil.disk_usage(ue).free / 2**30))
    if failures:
        raise SystemExit("Resolve missing checks in Docs/Setup.md before building.")
    print("Build prerequisites passed. A successful build and pair test are separate checks.")


def start_editor(ue: Path, kind: str, port: int, control: bool, log: Path | None = None,
                 probe: str | None = None, frames: tuple[int, int] | None = None, *,
                 sluice: bool = False, pace: str | None = None, station: str | None = None) -> list[str]:
    headless = kind == "host" or probe is not None
    gamepad = os.environ.get("WL_INPUT_PROOF") == "pad"
    exe = "UnrealEditor-Cmd.exe" if headless else "UnrealEditor.exe"
    path = ue / "Engine/Binaries/Win64" / exe
    if not path.is_file() or not (ROOT / "Binaries/Win64/UnrealEditor-Weirline.dll").is_file():
        raise SystemExit("Build the editor target first.")
    cmd = [str(path), str(PROJECT)]
    if station is not None and (station not in ("aid", "protected", "contested") or
                                control or pace or sluice or kind not in ("solo", "host", "join")):
        raise ValueError("Choose a single relief station without other trials")
    if kind == "edit":
        return cmd + ["-nop4", "-NoLiveCoding"]
    url = f"127.0.0.1:{port}" if kind == "join" else ENTRY + ("?Burden=0" if control else "")
    if pace is not None:
        if kind not in ("solo", "host") or pace not in ("full", "short") or control:
            raise ValueError("A single sprint duration must be chosen by the host")
        url += "?Pace=" + pace
    if sluice and kind in ("solo", "host"):
        url += "?Sluice=1"
    if station and kind in ("solo", "host"):
        url += "?Station=" + station
    cmd += [url, "-server" if kind == "host" else "-game", "-nop4", "-NoLiveCoding",
            "-nosplash", "-NoHotReload", "-NoSteam", "-MULTIHOME=127.0.0.1",
            "-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False"]
    if sluice and kind in ("solo", "join"):
        cmd.append("-WLSluice")
    if station and kind in ("solo", "join"):
        cmd.append("-WLStation")
    if kind == "host":
        cmd += [f"-port={port}"]
    if headless:
        cmd += ["-nosound", "-unattended", "-NoCrashDialog", "-NoScreenMessages",
                "-NoLogTimes", "-NoPause", "-NoLogWindow", "-NoAssetRegistryCache",
                "-nosaveddircleanup", "-NoAnalytics"]
        if frames:
            route = (station and probe in ("relief-treat", "relief-haul", "relief-owner")) or (
                sluice and probe in ("direct", "west", "advance", "rush", "escort", "barrels"))
            if not log or not (probe == "walk" or route):
                raise ValueError("Frames require a supported probe and its own proof folder")
            cmd += ["-RenderOffScreen", "-windowed", f"-ResX={frames[0]}", f"-ResY={frames[1]}",
                    "-WLFrames=" + log.parent.name]
        elif gamepad and probe in ("porter", "relief-break"):
            cmd += ["-RenderOffScreen", "-windowed", "-ResX=800", "-ResY=600"]
        else:
            cmd += ["-nullrhi"]
    else:
        cmd += ["-windowed", "-ResX=1280", "-ResY=800"]
    if log is not None:
        cmd += ["-abslog=" + str(log), "-FORCELOGFLUSH"]
    if probe:
        cmd += ["-WLProbe=" + probe]
        if gamepad:
            cmd += ["-WLPadTest", "-WLController"]
    return cmd


def targets(target: str):
    if target == "editor":
        return ["ShaderCompileWorker", TARGETS["editor"]]
    return [TARGETS[target]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["doctor", "sync", "generate", "build",
                                            "edit", "solo", "host", "join", "pair", "walk", "crossing", "relief"])
    parser.add_argument("--station", choices=["aid", "protected", "contested"], help="practice one rescue or recovery")
    parser.add_argument("--treat", action="store_true", help="give aid in place in the relief drive")
    parser.add_argument("--handoff", action="store_true", help="replace a disconnected helper in the relief drive")
    parser.add_argument("--repeat", action="store_true", help="start a second solo trip from the depot")
    parser.add_argument("--haul", choices=["spill","shield","detour"], help="return via a surge or its outer lane")
    parser.add_argument("--book", help="32 hexadecimal digits for a disposable solo locker")
    parser.add_argument("--visit", choices=["reserve", "recount"], help="continue the crossing through the clinic")
    parser.add_argument("--approach", choices=["direct", "west", "advance", "rush", "escort"], help="route for the crossing test")
    parser.add_argument("--pace", choices=["full", "short"], help="compare sprint duration under load at equal speeds")
    parser.add_argument("--sluice", action="store_true", help="enable the optional lookout trial")
    parser.add_argument("--target", choices=TARGETS, default="editor")
    parser.add_argument("--jobs", type=int, default=3, choices=range(1, 25))
    parser.add_argument("--port", type=int, default=17777)
    parser.add_argument("--impaired", action="store_true", help="pair test with simulated delay and loss")
    parser.add_argument("--reverse", action="store_true", help="let the second client claim the motor first")
    parser.add_argument("--crew", action="store_true", help="add two observers to the pair test")
    parser.add_argument("--control", action="store_true", help="disable the carrying sprint penalty")
    parser.add_argument("--survey", action="store_true", help="check aim, strafing and zoom on a rendered walk")
    parser.add_argument("--sound", action="store_true", help="measure the game mixer with its stereo output muted")
    parser.add_argument("--frames", choices=["standard", "narrow"], help="capture a rendered test off screen")
    parser.add_argument("--pad", action="store_true", help="exercise the gamepad path using Unreal key and stick events")
    parser.add_argument("--alternate", action="store_true", help="exercise a swapped and remapped controller layout")
    args = parser.parse_args()
    if args.alternate and (not args.pad or args.command != "crossing" or args.haul != "spill" or
                           args.approach not in (None, "direct")):
        parser.error("Use --alternate with a direct crossing, --pad, a clinic visit and --haul spill.")
    if args.pad:
        if args.command not in ("crossing", "relief"):
            parser.error("Use --pad with crossing or relief.")
        os.environ["WL_INPUT_PROOF"] = "pad"
    if sys.platform != "win32":
        parser.error("Use a Windows engine checkout, or run Tools/check.py for the portable checks.")
    if not 1024 <= args.port <= 65535:
        parser.error("Choose a port from 1024 through 65535.")
    if args.sluice and args.command not in ("solo", "host", "join"):
        parser.error("Use --sluice with solo, host or join.")
    if args.repeat and (args.haul != "spill" or args.approach not in (None,"direct") or args.book):
        parser.error("Use --repeat on a direct --haul spill with a fresh test locker.")
    if args.haul and not args.visit:
        parser.error("Use --haul after a --visit.")
    if args.book is not None and (not args.haul or args.approach == "advance" or
                                  not re.fullmatch(r"[a-fA-F0-9]{32}", args.book)):
        parser.error("Use --book with 32 hex digits and a solo --haul.")
    if args.haul == "shield" and not args.book:
        parser.error("Use --book with a filter from a previous solo trip.")
    if args.visit and (args.command != "crossing" or args.approach in ("escort", "rush")):
        parser.error("Use --visit with the direct, west or advance crossing.")
    if args.approach and args.command != "crossing":
        parser.error("Use --approach with crossing.")
    if args.approach == "rush" and not args.pace:
        parser.error("Choose --pace full or --pace short for the sprint drive.")
    if args.pace and (args.control or (args.command not in ("solo", "host") and args.approach != "rush")):
        parser.error("Use --pace with solo, host or crossing --approach rush. Leave --control off.")
    if args.station and (args.command not in ("solo", "host", "join", "relief") or args.pace or args.sluice or args.control):
        parser.error("Use --station with solo, host, join or relief, without other trials.")
    if (args.handoff or args.treat) and args.command != "relief":
        parser.error("Use --treat and --handoff with relief.")
    if args.treat and args.station not in (None, "aid"):
        parser.error("Treatment requires a living patient.")
    if args.impaired and not args.handoff and args.command != "pair" and args.approach not in ("advance", "escort"):
        parser.error("Use --impaired with pair, relief --handoff or crossing --approach advance or escort.")
    if args.reverse and args.command != "pair":
        parser.error("--reverse is only available for the pair test.")
    if args.crew and args.command != "pair":
        parser.error("--crew is only available for the pair test.")
    if args.control and args.command not in ("solo", "host", "walk"):
        parser.error("Use --control on the host or in solo play.")
    if args.survey and (args.command != "walk" or not args.frames):
        parser.error("Use --survey with a rendered walk.")
    if args.sound and (args.command != "walk" or not args.frames):
        parser.error("Use --sound with a rendered walk.")
    if args.frames and args.command not in ("walk", "crossing", "relief"):
        parser.error("Use --frames with walk, crossing or relief.")
    ue = engine_root()
    env = build_env(args.jobs)
    if args.command == "doctor":
        return doctor(ue, env)
    if args.command == "sync":
        args_sync = [str(ue / GIT_DEPS), "--threads=6", "--no-cache",
                     "--http-timeout-multiplier=3", "--max-retries=6"]
        args_sync += sync_filters(ue)
        sp.run(args_sync, cwd=ue, env=env, check=True)
    elif args.command in ("build", "generate"):
        doctor(ue, env)
        if args.command == "generate":
            command = [ue / "GenerateProjectFiles.bat", "-project=" + str(PROJECT),
                       "-game", "-engine", "-vscode"]
            sp.run(command, cwd=ue, env=env, check=True, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
            return
        initial = build_info.sources(ROOT)
        for target in targets(args.target):
            command = [ue / ENGINE_SCRIPT, target, "Win64", "Development",
                       "-Project=" + str(PROJECT), "-NoHotReloadFromIDE", "-NoXGE", "-NoUBA",
                       "-NoUBALocal", "-CompilerVersion=14.50.35717",
                       "-MaxParallelActions=" + str(args.jobs)]
            sp.run(command, cwd=ue, env=env, check=True, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
        if args.target == "editor":
            build_info.record(ROOT, ue, REVISION, initial)
    elif args.command == "relief":
        from relief import exercise
        exercise(ue, env, args.station or "aid", args.frames or "standard", args.port,
                 args.treat, args.handoff, args.impaired)
    elif args.command == "crossing":
        from trial import exercise
        exercise(ue, env, args.approach or "direct", args.frames or "standard", args.port, args.impaired,
                 args.pace, args.visit, args.haul, args.book, args.repeat, args.alternate)
    elif args.command == "walk":
        from walk import exercise
        exercise(ue, env, args.control, args.frames, args.sound, args.survey)
    elif args.command == "pair":
        from pair import exercise
        exercise(ue, env, args.port, args.impaired, args.reverse, args.crew)
    else:
        if args.command in ("solo", "join"):
            from workshop import verify, verify_lock, verify_station
            art = verify()
            print("Local artwork", art, flush=True)
            if args.sluice:
                print("Local trial", verify_lock(art["layout"]), flush=True)
            if args.station:
                print("Local station", verify_station(art["layout"]), flush=True)
            build_info.verified(ROOT, ue, REVISION)
        cmd = start_editor(ue, args.command, args.port, args.control,
                           sluice=args.sluice, pace=args.pace, station=args.station)
        sp.run(cmd, cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
