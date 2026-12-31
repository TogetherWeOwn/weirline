# Prepare a Windows workspace

Use separate sibling directories. Keep the engine source, binary content and generated files out of the source tree. Choose a drive with room for a full source build, compiler intermediates and the shader cache. The Windows rendering target uses Direct3D 12 and Shader Model 6. Confirm the adapter and the selected feature level in the launch log. A cold shader cache can take several minutes. Server and headless movement checks use no graphics device.

```text
Work/
  UE59/        engine source, dependencies and build products
  Game/        this checkout
  Proof/       optional local measurements
```

## 1. Prepare the machine

Install 64-bit Git with Git LFS, Python 3.11 or newer and Visual Studio Build Tools 2026. Import [Weirline.vsconfig](../Weirline.vsconfig) in the Visual Studio Installer. Existing compiler families can stay alongside it.

Use the 14.50 toolset with an updated compiler. The family directory can say 14.50.35717 while the compiler itself is newer. The check looks for compiler 19.50.35723 or later in that family. The project targets Windows SDK 10.0.26100.0. The .NET Framework 4.8 SDK and targeting pack serve a different purpose from the bundled .NET SDK.

For an editor, Visual Studio Code with C++ support works with the workspace generator. The command-line build works without an IDE. DCC tools are optional until a task needs them.

## 2. Prepare the engine

Use the engine vendor's source distribution under its terms. The supported tag is `5.9.0-release`. Keep it at `3eff67728f3af055923319b71972e86b39cc77bd`. An installed binary editor alone cannot run these source build instructions.

On a new machine, run the engine's supplied `Setup.bat` in its own directory to install platform prerequisites. For an existing provisioned Windows machine, `sync` runs the engine dependency manager for the Windows workflow. It does not install system packages. Sync and compile in separate steps. Never run two build or setup jobs against the same engine directory.

```powershell
Set-Location D:\Work\Game
$env:UE_ROOT = 'D:\Work\UE59'
python -B Tools/dev.py sync
python -B Tools/dev.py doctor
```

The sibling `UE59` is the default when `UE_ROOT` is unset. The scripts supply standard Windows program paths to their own child processes. If the machine has no configured package source and the workstation permits the public NuGet feed, set `$env:WL_NUGET_ORG = '1'` in this shell. The build will then set its restore source to `https://api.nuget.org/v3/index.json`. No global NuGet configuration is edited.

## 3. Build and play

```powershell
python -B Tools/dev.py generate
python -B Tools/dev.py build --jobs 3
python -B Tools/dev.py walk
python -B Tools/dev.py walk --control
python -B Tools/dev.py pair
```

For a windowed run, restore the [development kit](Assets.md) and run `python -B Tools/dev.py solo`. Without the kit, the checks above still cover compilation and the headless simulation.

`generate` creates project files for VS Code. It is optional. `build` compiles the shader worker and then WeirlineEditor in Development by default. Use `--jobs 1` or `--jobs 2` while sharing memory with another job. Preserve build products after an interrupted compile. Rerunning the same build lets the engine reuse completed work.

`edit` opens the editor. The map is created when play starts. `solo --control` removes the sprint penalty. For manual loopback play, start `host` and then `join` in two separate shells on the same PC. Specify the same `--port` on all processes if UDP 17777 is busy.

`build --target server`, `--target client` and `--target game` request separate native targets. These targets require cooked content to run outside the editor. Building the editor and running the local network proof make no claim about cooking, packaging or a public service.

## Match the build to the test

After a successful editor build, `Saved/Proof/build.json` records the engine revision and hashes of the project sources, default configuration, descriptor, worker, editor executables and game module. The automated runs check those files before and after play and include the record in their result.

`solo` and `join` check the record before launch. If it is missing or out of date, run `python -B Tools/dev.py build` and try again. `host` and `edit` skip this check.

The hashes catch an accidental stale binary. They do not authenticate a build or account for local engine edits, saved settings or optional content. Use a clean checkout for measurements you share.

## Check the player's view

`walk` sends simulated E, Q, W and left Shift presses and releases to the local player controller. It checks the input order, actions, replies and resulting positions. This covers the game bindings. It does not cover the physical keyboard, window focus, mouse, zoom or menus. It measures the loaded sprint, attempts an out-of-reach delivery, sets down the motor, takes it again and walks to the pump. The control run changes sprint speed alone. Both runs must reproduce the server decisions. This is a technical check. It cannot say whether the game feels good.

Use a GPU for the two off-screen checks.

```powershell
python -B Tools/dev.py walk --frames standard
python -B Tools/dev.py walk --frames narrow
```

Open the run folder printed by each command. Check the five PNGs at 1280 by 800 and 800 by 600. Look for an identifiable motor, visible change on pickup, the dropped motor at the player’s feet, the choice of fitting or dropping it by the pump and an obvious end state. Check labels against the frame edges and the player. A passing PNG header and dimension check cannot judge a picture. The logs, frames and pass records stay in `Saved/Proof`.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Missing compiler or SDK | Reopen the Build Tools installer and compare the individual components to the project file. |
| Restore fails before C++ begins | Verify the package source in the shell that will build. Check the first error in the build output. |
| Memory pressure | Finish the other heavy job, reduce `--jobs` and rerun. Keep the existing intermediates. |
| Cannot generate or open the editor | Verify the engine commit, the Windows dependencies and the editor module. Inspect the engine's UnrealBuildTool log. |
| Network check fails | Keep the run-specific directory printed by `pair`. Compare the host and client events in order. |
