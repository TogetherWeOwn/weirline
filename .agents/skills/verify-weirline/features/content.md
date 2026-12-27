# Restore an approved content revision

A developer should get only the exact game revision selected by the private manifest. An empty set is valid.

## Sub-features

- Verify an existing local cache.
- Load an authorized mirror in a fresh checkout and verify it again offline.

## How to get to it (user POV)

From the project directory, use an authorized read-only mirror or an existing local cache. No credential belongs in a command, a build log or the public checkout. Read [Asset intake](../../../../Docs/Assets.md).

## Driving it with the depot

Run `python -B Tools/depot.py --verify` for the existing cache. For a fresh restore set `WL_MIRROR` to the authorized local mirror and run `python -B Tools/depot.py --mirror "$env:WL_MIRROR"` in PowerShell. Repeat the verification and compare the reported pin and file count. Confirm `git status --porcelain` is still empty. Run `python -B Tools/check.py` for the bad manifest, wrong revision and incomplete approval cases.

## Gotchas

A missing mirror blocks the fresh restore. Do not substitute sample records. Offline verification checks bytes against the chosen manifest. It cannot grant approval or prove a decision is still current. Do not open or import unapproved binaries.
