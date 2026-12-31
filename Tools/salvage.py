"""Compare the saved locker with the salvage trips, including optional supply orders."""
import argparse
import json
import subprocess as sp
import uuid

import build_info
import dev
import fieldnotes
import home
import pad
import walk
import workshop
from drivers import require, verify_processes


def check_locker(ledger, plate):
    first, second = (8, 1) if plate else (1, 8)
    require(len(ledger) == 8, "Expected two completed trips")
    a, b = ledger[1][3], ledger[4][3]
    require(a >= 0 and b >= 0, "Missing carrier")
    require(ledger == [
        (1, 1, 0, -1, 0, 0),
        (2, 1, first, a, 2, 0),
        (3, 1, 2, a, 2, 0),
        (4, 4, 0, -1, 0, 0),
        (5, 4, 3, b, 2, 0),
        (6, 4, 5, b, 2, 0),
        (7, 4, second, b, 7, 0),
        (8, 4, 2, b, 7, 0)
    ], "Expected a deposit, a repair, a new trip, one use and a different part")


def check(rows, folder, size, book, build, controls, plate):
    verify_processes({"pilot": rows}, False)
    by_pad = controls != "mouse"
    edges = pad.readings(rows, controls == "alternate") if by_pad else {}
    require(sum(f"WL select index=5 gamepad={int(by_pad)}" in r for r in rows) == 1, "Wrong route or input")
    require(sum("WL click kit " in r for r in rows) == (0 if by_pad else 4), "Wrong card clicks")
    require(sum("WL selection cancelled " in r for r in rows) == 2, "Back did not leave the cache available")
    require(not any("WL start round=" in r or "WL visit " in r for r in rows), "Unexpected detour")
    require(sum("WL salvage complete " in r for r in rows) == 2, "Missing return trip")
    for icon in ("crate", "filter", "plate"):
        require(sum(f"WL salvage icon={icon}" in r for r in rows) == 2, "Missing pack art")
    required = ["routes", "sandbags", "stagger", "flow", "interrupt", "retreat", "next-locker", "next-worn"]
    for prefix in ("first-", "next-"):
        required.extend(prefix + s for s in ("choice", "setdown", "warning", "banked", "ready"))
    required.extend(["wound", "treated", "next-wound", "next-treated"])
    required.extend(["first-spill", "next-spill" if plate else "next-protected"])
    if plate:
        required.append("stopped")
    require(sum("WL kept motor after hit rev=1" in r for r in rows) == int(plate), "Wrong impact protection")
    effects = [int(hit[2]) for r in rows if (hit := home.PULSE.search(r))]
    require(effects == [1, 3, 1, 3 if plate else 4], "Wrong steam response")
    ids = fieldnotes.launch_records(rows, "home")
    require(len(ids) == 2, "Expected separate reports")
    for run in ids:
        record = fieldnotes.read_native(dev.ROOT / "Saved/Playtests/script" / run)
        require(record["origin"] == "script" and record["build"] == build and record["complete"]
                and len(record["notes"]) == 2, "Incomplete scripted feedback")
    names = walk.check_frames(folder, size, [s + ".png" for s in required])
    observed = [tuple(map(int, hit.groups())) for r in rows if (hit := home.TRANSFER.search(r))]
    check_locker(observed, plate)
    require(home.load(dev.ROOT, book) == observed, "The closed locker differs from the game")
    return dict(build=build, book=book, inputs=controls, pad=edges, first="plate" if plate else "filter",
                records=ids, receipts=observed, effects=effects, size=size,
                frames={name: build_info.digest(folder / name) for name in names})


def launch(controls, book, *flags):
    root, ue = dev.ROOT, dev.engine_root()
    folder = root / "Saved/Proof" / uuid.uuid4().hex.upper()
    folder.mkdir(parents=True)
    print("Salvage proof", folder, flush=True)
    if controls == "alternate":
        pad.alternate_layout(folder)
    log = folder / "pilot.log"
    size = (800, 600) if controls == "mouse" else (1280, 800)
    command = dev.start_editor(ue, "solo", 17964, False, log, "direct", size, sluice=True)
    command[2] = dev.ENTRY
    command.remove("-WLSluice")
    command.extend(["-WLRouteMenu", "-WLRouteTest=5", "-WLBook=" + book, "-WLFieldCare", *flags,
                    "-WLObserve", "-WLProofCase=1", "-WLMarkKit"])
    if controls == "mouse":
        require("-WLPadTest" not in command, "Unset WL_INPUT_PROOF for a mouse drive")
        command.append("-WLClickKit")
    elif "-WLPadTest" not in command:
        command.extend(["-WLPadTest", "-WLController"])
    with (folder / "pilot.stdout").open("xb") as out:
        sp.run(command, cwd=root, env=dev.build_env(3), stdin=sp.DEVNULL, stdout=out, stderr=sp.STDOUT,
               check=True, timeout=360, creationflags=sp.BELOW_NORMAL_PRIORITY_CLASS)
    rows = log.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    return folder, size, rows


def verify_order(book, controls, receipts):
    evidence = []
    for reuse in (False, True):
        flags = ("-WLPlate", "-WLResumeKit") if reuse else ("-WLServicePlate", "-WLShortKit")
        folder, size, rows = launch(controls, book, *flags)
        verify_processes({"pilot": rows}, False)
        if controls != "mouse":
            pad.readings(rows, controls == "alternate")
        require(any("WL pump stage=3 cooldown=0.60" in row for row in rows), "Pump lost on restart")
        recovered = [float(row.split("after=")[-1]) for row in rows if "WL case recovered after=" in row]
        require(len(recovered) == 1 and .60 <= recovered[0] < 1.45, "Missed the early recovery window")
        require(sum("WL salvage complete " in row for row in rows) == 1, "Missing delivery")
        observed = [tuple(map(int, hit.groups())) for row in rows if (hit := home.TRANSFER.search(row))]
        require(len(observed) == (5 if reuse else 4), "Wrong receipt count")
        actor = observed[1][3]
        require(actor >= 0, "Missing carrier")
        expected = [
            (13, 13, 0, -1, 0, 0), (14, 13, 3, actor, 2, 0), (15, 13, 5, actor, 2, 0),
            (16, 13, 1, actor, 16, 0), (17, 13, 2, actor, 16, 0)
        ] if reuse else [
            (9, 9, 0, -1, 0, 0), (10, 9, 1, actor, 10, 0), (11, 9, 2, actor, 10, 0),
            (12, 9, 9, actor, 2, 0)
        ]
        require(observed == expected, "Order, service or plate use differs")
        receipts = receipts + expected
        require(home.load(dev.ROOT, book) == receipts, "Saved locker differs from the completed trips")
        if reuse:
            require(sum("WL kept motor after hit rev=1" in row for row in rows) == 1, "Plate did not protect")
        frames = ["next-worn.png", "stopped.png"] if reuse else ["first-short.png", "first-trade.png", "first-restored.png"]
        frames.extend(["wound.png", "treated.png"])
        walk.check_frames(folder, size, frames)
        evidence.append(dict(run=folder.name, recovered=recovered[0], receipts=observed,
                             frames={name: build_info.digest(folder / name) for name in frames}))
    return evidence


def exercise(controls, plate, orders=False):
    root, ue = dev.ROOT, dev.engine_root()
    require(not (root / "Local/Study/Service.txt").exists()
            and not (root / "Saved/Playtests/Invite.txt").exists(), "Use a local development checkout")
    build = build_info.verified(root, ue, dev.REVISION)
    kit = workshop.verify()
    workshop.verify_lock(kit["layout"])
    workshop.verify_cargo()
    workshop.verify_salvage(root)
    book = uuid.uuid4().hex.upper()
    require(not (root / f"Saved/Depot/test-{book}.sqlite").exists(), "Locker already exists")
    flags = ("-WLRepeat", "-WLPlate") if plate else ("-WLRepeat",)
    folder, size, rows = launch(controls, book, *flags)
    proof = check(rows, folder, size, book, build["inputs"], controls, plate)
    if orders:
        proof["orders"] = verify_order(book, controls, proof["receipts"])
    require(build == build_info.verified(root, ue, dev.REVISION), "Build changed during play")
    (folder / "pass.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print("PASS four returns" if orders else "PASS two returns", controls, proof["first"], proof["effects"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--controls", choices=("mouse", "pad", "alternate"), default="mouse")
    parser.add_argument("--plate", action="store_true", help="repair armor first instead of the filter")
    parser.add_argument("--orders", action="store_true", help="start with armor and test two cold restarts")
    args = parser.parse_args()
    exercise(args.controls, args.plate or args.orders, args.orders)
