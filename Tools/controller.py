"""Use the game viewport to set up a controller, play the yard and leave feedback."""
import argparse
import json
import subprocess as sp
import uuid

import build_info
import dev
import fieldnotes
import pad
import walk
import workshop
from drivers import require, verify_processes

IMAGES = ("routes", "controls", "threshold", "swapped", "letters", "answer")


def check_setup(rows, mixed):
    verify_processes({"pilot": rows}, False)
    selections = [i for i, line in enumerate(rows) if "WL select " in line]
    require(len(selections) == 1 and rows[selections[0]].endswith("WL select index=2 gamepad=1"),
            "The route picker must start practice once by controller")
    cut = selections[0]
    intro, journey = rows[:cut], rows[cut + 1:]
    require(not any(marker in line for line in intro for marker in
                    ("WL study ", "WL local record", "WL key ", "WL padedge ", "WL shelf ")),
            "The route picker started a journey before selection")
    require(sum(line.endswith("WL layout reloaded after swap and restore") for line in journey) == 1,
            "The restored bindings did not persist")
    signal = f"WL live stick readings and neutral verified mixed={int(mixed)}"
    require(sum(line.endswith(signal) for line in journey) == 1, "Missing stick and resume evidence")
    loss = [line.split("WL controller loss ", 1)[1] for line in journey if "WL controller loss " in line]
    expected = ["cleared trip exit", "cleared feedback exit", "preserved draft and answer"] if mixed else []
    require(loss == expected, "Unexpected controller interruption or lost draft")
    keys = [line for line in journey if "WL slate button=" in line]
    require(len(keys) == 23 and all(line.endswith(" handled=1") for line in keys),
            "The form missed a button")
    return intro, journey


def exercise(size, mixed):
    root = dev.ROOT
    ue = dev.engine_root()
    build = build_info.verified(root, ue, dev.REVISION)
    require(not (root / "Local/Study/Service.txt").exists()
            and not (root / "Saved/Playtests/Invite.txt").exists(), "Use a local development checkout")
    kit = workshop.verify()
    folder = root / "Saved/Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Controller proof", folder, flush=True)
    log = folder / "pilot.log"
    command = dev.start_editor(ue, "solo", 17995, False, log, "barrier", None)
    command.remove("-nullrhi")
    if "-WLPadTest" not in command:
        command += ["-WLPadTest", "-WLController"]
    command += ["-RenderOffScreen", "-windowed", f"-ResX={size[0]}", f"-ResY={size[1]}",
                "-WLFrames=" + folder.name, "-WLObserve", "-WLProofCase=5", "-WLRouteMenu", "-WLRouteTest=2"]
    if mixed:
        command.append("-WLKeysInSetup")
    with (folder / "pilot.stdout").open("xb") as out:
        sp.run(command, cwd=root, env=dev.build_env(3), stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
               check=True, timeout=160, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
    rows = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    intro, journey = check_setup(rows, mixed)
    for part in (intro, journey):
        workshop.confirm(root, kit, part)
    frames = walk.check_frames(folder, size, [name + ".png" for name in IMAGES])
    inputs = pad.readings(journey)
    name, = fieldnotes.launch_records(journey, "yard")
    record = fieldnotes.read_native(root / "Saved/Playtests/script" / name)
    require(record["origin"] == "script" and record["build"] == build["inputs"] and record["complete"],
            "Unexpected script recording")
    page, info = fieldnotes.save(record, folder / "Reports")
    require(page.is_file() and len(info["marks"]) == 1 and info["blocks"] and info["blocks"][0]["backed_away"],
            "No feedback at contact or no return to play")
    require([note[3] for note in record["notes"]] == ["go", "1"]
            and record["notes"][0][1] and record["notes"][0][2]
            and record["notes"][1][1:3] == [0, 0], "Typed and targeted notes must both survive")
    require(build == build_info.verified(root, ue, dev.REVISION), "Build changed during play")
    proof = dict(input=inputs, build=build["inputs"], mixed=mixed, size=size, run=name,
                 frames={n: build_info.digest(folder / n) for n in frames})
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS controller setup, sticks, route picker and two answers", size, "mixed" if mixed else "pad")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--small", action="store_true", help="Run at 800 by 600")
    parser.add_argument("--mixed", action="store_true", help="Switch devices and simulate losing the controller")
    args = parser.parse_args()
    exercise((800, 600) if args.small else (1280, 800), args.mixed)
