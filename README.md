# Weirline

Carry one motor across a flood-control yard. Fit it to a pump. If the carrier leaves, someone else can finish the job.

This development branch holds a Windows Unreal Engine 5.9 C++ project. The playable yard uses engine primitives. No private content, storage account or online service is needed to work on the rules.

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
python -B Tools/dev.py solo
```

Move with WASD. Aim with the mouse. Scroll to zoom. Hold Shift to sprint. E lifts or installs the motor. Q sets it down. The green station is north of the loading pad.

[Network proof](Docs/Network.md) describes the two-client test and what it leaves untested. [Asset workflow](Docs/Assets.md) covers original source files and imports. [Agent instructions](AGENTS.md) map tasks to checks.

The scope is a development exercise on loopback. Account services, persistent inventories, combat and public hosting are outside this build.
