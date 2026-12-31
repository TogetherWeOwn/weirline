# Build on Windows

Use a separate Unreal Engine source checkout at the commit in `Tools/dev.py`. Set `UE_ROOT` to its root, or name the sibling folder `UE59`. Install Python 3.11 or later, Git LFS, and the Microsoft tools listed in `Weirline.vsconfig`. Use a configured NuGet source. Setting `WL_NUGET_ORG=1` selects the public source for this process.

```powershell
python -B Tools/dev.py doctor
python -B Tools/dev.py build
python -B Tools/dev.py build --target game
python -B Tools/dev.py build --target server
```

On an empty engine checkout, run `python -B Tools/dev.py sync` for dependencies first. The doctor checks the revision, build tools, Windows SDK, package restore and engine assets. Each build records the game inputs and resulting product digests in `Saved/Proof`.

## Start a session

Put the matching seven-region workshop exports in `Local/Reach`, including Graving Dock. A complete kit for this branch contains 37 PNG files, 115 WLM models and 41 mono 16-bit PCM WAV clips at 24 kHz. It also includes `advances.bin` for text spacing and `grip.bin` for equipment placement.

- The HUD loads 26 PNG atlases at startup, including `chart-dock.png`, `dockgear.png` and `dockfolk.png`. The stage also loads `body.png` and `held.png` at startup, one terrain PNG for each of the seven regions on entry, and `wet-west.png` and `wet-east.png` on entry to Graving Dock.
- The stage loads `bridge.wlm` at startup. The full model inventory also includes seven terrain WLMs, `wet-west.wlm` and `wet-east.wlm`, 20 body models (`body00.wlm` through `body19.wlm`), 64 held models (`held00.wlm` through `held63.wlm`), and 21 Dock fixture models (`fixture-08.wlm` through `fixture-28.wlm`). These files load as their regions, appearances or fixture states are needed.
- The audio loader reads all 41 WAV clips at startup, including the Dock additions `bilge.wav`, `splash.wav`, `sluice.wav`, `ratchet.wav` and `rivet.wav`.

Check the restored files against their manifest before starting. Source art, rendered media and local profiles stay out of version control. Keep editable originals and their provenance with each private kit.

```powershell
python -B Tools/dev.py solo
```

For a local network check, use `host` and `join` in separate terminals. The default port is 17777 and the address is loopback. Keep the host profile separate from the solo profile. A second writer must refuse a busy or invalid campaign file. Relaunch the same profile to check the stored winch after a successful extraction.

Run tests in dedicated profiles. The game has no built-in accounts or service for internet play.
