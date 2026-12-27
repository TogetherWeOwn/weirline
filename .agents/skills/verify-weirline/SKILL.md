---
name: verify-weirline
description: Drive the Weirline Unreal yard and the offline tools. Use to verify pickup, burden, delivery, cover, recovery, controls, presentation or private content intake.
---

# Verify Weirline

Choose an entry in the [feature map](features/README.md). Work in your own clean checkout. Use Windows for game tests. The content recipe needs only Git, Python and a private mirror. Keep each engine checkout and the GPU exclusive to one build or play session. Leave a shared desktop alone.

## Launch

Start in the project root on a prepared machine. Follow [Setup](../../../Docs/Setup.md) for the engine and compiler. Rendered drives require the local art kits from Docs/Assets.md. Headless checks of the original delivery work without them. Use the following sequence for a game drive. For a content-only task skip the editor build and use the cache verification as its doctor.

```powershell
git status --porcelain
git rev-parse HEAD
python -B Tools/check.py
python -B Tools/dev.py doctor
python -B Tools/dev.py build --jobs 3
```

Read the exit of each command before continuing. A build writes `Saved/Proof/build.json`. A walk is ready when the local player receives revision zero. A network run also requires a listening loopback host and a connected client. The tools wait for those observations. A process ID is insufficient.

## Doctor

For an engine task, run `python -B Tools/dev.py doctor` on Windows before a drive and again after any unexpected result. Reconcile its revision with the project pin. It checks prerequisites. The drive separately verifies the build record. Resolve any stale product or missing pin first. Do not edit the record. Use a fresh checkout for a clean baseline. Do not delete another person's settings.

## Drive

Use the exact command in the selected feature. Run one drive at a time. For a human playtest, `python -B Tools/dev.py solo` opens a window. Use it only when the screen is available. For unattended play use `walk`, `pair` or `crossing`. The GPU checks use off-screen rendering.

## Evidence

Save the commit, actual command, exit, expected result and the new proof directory printed by each drive. Read the log and `pass.json` from that same directory. Check what the player did and what changed. A capture requires inspection. A fixture verifies the reader. A replay checks agreement. Neither can replace a live run. Report a missing or blocked path with its reason. Report a failed check even when a later attempt passes.

For changes to the proof itself, reproduce a known failure in an isolated copy using an unchanged expectation. Confirm that it fails for the intended reason and the clean version passes. Review a proposed change to the expected behavior separately. Do not promote private traces, captures or candidate art to a public baseline.

## Cleanup

`check.py` removes its temporary executable. `walk` exits after delivery. `pair` closes only the processes it started and releases its port. After interruption verify those process IDs and their command lines before acting. Close only your own manual sessions. Preserve evidence outside source control. Confirm the proof directory and logs survived.

## Helpers

The project commands are the harness. Run `python -B Tools/check.py --help` and `python -B Tools/dev.py --help` for flags. No live editor bridge or extra package is required.
