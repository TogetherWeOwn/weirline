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

Put the matching private workshop exports in `Local/Reach`. Source art, rendered media and local profiles stay out of version control. The six-region kit contains 31 PNG files, 91 WLM models and 36 mono PCM clips at 24 kHz. It also includes `advances.bin` for text spacing and `grip.bin` for equipment placement. Check the restored files against their manifest before starting. Keep editable originals and their provenance with each private kit.

```powershell
python -B Tools/dev.py solo
```

For a local network check, use `host` and `join` in separate terminals. The default port is 17777 and the address is loopback. Keep the host profile separate from the solo profile. A second writer must refuse a busy or invalid campaign file. Relaunch the same profile to check the stored winch after a successful extraction.

Run tests in dedicated profiles. The game has no built-in accounts or service for internet play.
