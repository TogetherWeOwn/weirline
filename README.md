# Weirline

Carry one motor across a flood-control yard. Fit it to a pump. If the carrier leaves, someone else can finish the job.

This development branch holds a Windows Unreal Engine 5.9 C++ project. The game draws a private development kit over a shared, server-owned collision layout. Public source checks, solo control tests without rendering and loopback network tests work without artwork.

## Salvage run

The local Development build adds one decision to a return trip. Choose a cartridge or a dented plate. Carry it home to save it, repair it and wear it on the next crossing. A filter keeps a case in hand through one steam surge. A plate stops one direct hit. The locker is separate from the original return trip.

Use the [salvage guide](.agents/skills/verify-weirline/features/salvage.md) for the controls, two-trip check and limits. It needs a prepared Windows checkout. No guest build is required.

## Start here

Use Python 3.11 or newer, Git and a C++20 compiler.

```sh
python -B Tools/check.py
```

For the Windows build, follow [Setup](Docs/Setup.md). With a prepared engine checkout, run these from the project root.

```powershell
python -B Tools/dev.py doctor
python -B Tools/dev.py build
python -B Tools/dev.py walk
python -B Tools/dev.py pair
```

For visual play, restore the [development kit](Docs/Assets.md), then run `python -B Tools/dev.py solo`.

Move with WASD. Aim with the mouse. Scroll to zoom. Hold Shift to sprint. E lifts or installs the motor. Q sets it down. The intake north of the loading pad turns green when the motor is fitted.

On a controller, move and aim with the sticks. Use A to lift or fit, B to set down, and Menu for setup. Read [Controller and keyboard](Docs/Controller.md) for all contexts and remapping.

[Network proof](Docs/Network.md) describes the two-client test and what it leaves untested. [Asset workflow](Docs/Assets.md) covers original source files and imports. [Agent instructions](AGENTS.md) map tasks to checks.

The salvage locker stays on one machine. The loopback exercises use separate, temporary state. Account services and public hosting are outside this build.
