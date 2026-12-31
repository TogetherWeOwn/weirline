# Asset intake

The game separates development candidates from the approved depot. A prototype, a favorable comment or a presentation file gives no permission to ship an asset. The depot starts empty. Keep editable originals and engine imports private.

## Local development kit

Visual play uses a locally built yard, courier, machine and instrument panel. On a prepared workstation, copy the matching `Intake.wlp` and `Intake.json` from the trusted workshop build into `Local/Intake/`. Both stay outside Git. Validate them before playing.

```powershell
python -B Tools/workshop.py
python -B Tools/check.py --field-kit Local/Intake/Intake.wlp
python -B Tools/dev.py walk --frames standard
```

The first command verifies the local receipt, size, layout and digest. A local receipt cannot establish where a file came from. The second runs the same C++ parser the game uses and checks the delivery paths. The third starts the built game and records the kit used by that run. Compare the captures at their actual size. A kit read or screenshot alone cannot prove visual quality.

## Return clinic and cargo

The return route requires the full clinic kit in `Local/Round/`. Restore these files from the same workshop build.

- `Book.txt` has one `key|title|body` entry per line. Each field is required. Titles are limited to 25 characters and bodies to 180. The required keys are `Arrival`, `Off`, `On`, `Full`, `Tag`, `Easy`, `Tight`, `Sign`, `Signed`, `Lock`, `Morning`, `Read`, `Mismatch`, `Listen`, `Drunk`, `Untouched`, `Pipe`, `Cup`, `FoundPipe`, `FoundCup`, `Reserve`, `Audit`, `Taps`, `Cot`, `Desk` and `Dock`.
- The eight base cues are `prime.pcm`, `fill.pcm`, `cap.pcm`, `tally.pcm`, `latch.pcm`, `paper.pcm`, `cup.pcm` and `boot.pcm`. Each contains raw 16-bit samples and is 2 to 960,000 bytes long.
- The sixteen room images are `Dry.png`, `Flow.png`, `Rise.png`, `Book.png`, `New.png`, `Beds.png`, `Off.png`, `On.png`, `porter.png`, `flask.png`, `tight.png`, `loose.png`, `drunk.png`, `key.png`, `tag.png` and `cup.png`. Each is at most 2048 pixels per side and 6,500,000 bytes.

The `Local/Round/Pressure/` effects and `Local/Round/filter.png` are optional for salvage.

Put the private workshop's `Haul.png`, `Core.png` and `cargo.json` in `Local/Round/Cargo` for the return trip. The torso sheet has five rows of eighteen 192-pixel cells. It uses the motor's boot frames, grip positions and stride. The ground drawing uses one cell, with its bottom contact at 75% of the height. Both images use 8-bit RGBA with no interlace. The clinic alone still works without this kit.

Enable `-WLHome` for the whole return crew, including clients. Before and after a return drive the checker verifies both file digests and header dimensions. Check `home/loaded.png`, `home/setdown.png`, `home/burst.png` and `home/banked.png` at game size. Only a spill has a burst. The core should leave the courier when set down, sit at the server's reported point, then disappear from both places once stored.

The WLY2 kit is little-endian. It contains nine BGRA sheets, projected materials, triangle positions and lamp locations. World positions in the kit use east, north and up in metres. In play, X points north, Y points east and distances use centimetres. The code defines collision even on a headless server. Change the private scene and regenerate `Rules/WeirlineSite.h` together if a footprint moves.

The workshop is for original development art only. It never writes to the approved depot or creates a review record. Shipping and public redistribution require a separate decision.

## Admit one item

1. Establish the gameplay purpose, acceptance check and rights. Keep a private decision record for the exact revision. Record the original creator or license and permitted use.
2. Keep the editable source, export recipe, units, origin and dependencies together. Give an import a stable lowercase ID. Check scale, silhouette, collision, performance and readability at play distance.
3. Put files in private object storage under `blobs/<sha256>`. Fetch each back and verify the bytes before it can enter a manifest. Never use public links to shuttle data.
4. Have the game reviewer record the accepted revision separately. Retrieve each decision with read-only access. A batch can include more than one decision, but it must include the complete set of files covered by each.
5. Review the full batch. Store the exact UTF-8 manifest under `manifests/<sha256>.json`. Only then change the pin in `Tools/depot.py` on a reviewed branch. Keep old pins available for rollback.

Schema 1 has project `Weirline`, channel `prototype` and a list called `assets`. Each entry has `id`, `kind` (source or import), `format`, `size` in bytes, `sha256`, `rights` (original or licensed) and `approval` (a private decision ID of the form `decision-` followed by 16 lowercase hex characters). A correctly formatted ID does not establish approval. The reviewer must check the private record and exact files before accepting a new pin.

## Private review record

The game reviewer controls `decisions/<approval>.json`. Keep that write permission separate from the people and jobs staging media. Do not generate decisions from a manifest or a vote. Include these fields only.

| Field | Required value |
| --- | --- |
| `schema`, `project`, `channel` | Integer 1, `Weirline`, `prototype` |
| `approval`, `status` | The exact decision ID and `approved` |
| `files` | An object keyed by `kind/id.format` with forward slashes. Each value contains exactly `size`, `sha256` and `rights` for that file. |

The downloader matches all records before fetching media and keeps them with the cache for offline verification. A change to a file, its role, its name or its rights needs another review. Offline checks cannot authenticate the reviewer or discover withdrawals. For an intake review use an empty cache and a trusted current remote. Never include a person’s details in the record.

## Retrieve and verify

Use a read-only mirror of that object layout, or a separately configured read-only rclone remote. Neither is required by CI or solo play.

```powershell
python -B Tools/depot.py --mirror D:\Work\AssetMirror
python -B Tools/depot.py --verify
```

For a configured private remote use `--remote profile:bucket` in place of `--mirror`. No credentials belong in the repository or command. Executables, absolute paths and unknown fields are refused. A batch becomes visible under `Local/Depot/<pin>` only after every object checks out. An invalid existing cache is reported and left in place for inspection. The tool never imports, opens or publishes an asset.

Reverting the pin selects the previous batch. A clean checkout still works with no batch at all.

## Optional lookout trial

The trial uses a separate private folder named Local/Sluice with Sluice.wlx and Sluice.json. Keep the existing yard in Local/Intake. WLS1 contains two BGRA sheets and forty-four mono takes at 48 kHz. The receipt must name the same layout as the installed yard. The reader also checks every plate and playing voice.

Run `python -B Tools/check.py --lock-kit Local/Sluice/Sluice.wlx` before using the candidate. Start `python -B Tools/dev.py solo --sluice` to try it. For loopback, use `host --sluice` and `join --sluice` on separate command lines. The host needs only the matching executable. A client needs both local kits. Omit the option for the original delivery.

Aim at chest level. Click to fire, press R to change loads and Q to put the motor down. A closing ring marks the watcher's aim. When it turns red the point is fixed and a sidestep can clear the line. A hit makes a courier put down the motor. Two hits make the watcher retreat. Anyone can recover the same motor in this trial. Nothing here changes permanent possessions.

## Practice station

The optional exercise uses the private pair `Local/Station/Station.wlr` and `Local/Station/Station.json` alongside the existing yard. The host needs neither image sheet. Use `python -B Tools/check.py --station-kit Local/Station/Station.wlr` to check the file and play all the clips through the portable mixer. The launcher checks the candidate status, layout and digest. A live run must also report the imported bank and actual sounds heard in its recording.

WLR1 has a 16-byte header with the magic, little-endian layout, sample rate and clip count. Two BGRA sheets carry twelve frames of eight actions and four objects at 128 pixels per cell. The six sounds each have three takes of 57,600 signed 16-bit mono samples at 48 kHz. Keep both files and all output under ignored paths.

## Salvage bench

The local salvage route uses the yard, lookout, clinic and return cargo kits. Keep the three original square RGBA icons under `Local/Salvage/` as `crate.png`, `filter.png` and `plate.png`, each 192 pixels on a side and at most 500,000 bytes. Keep the editable sources and export receipts in the private workshop. The [two-trip drive](../.agents/skills/verify-weirline/features/salvage.md) checks the required local files before launch and verifies all three icon imports on both trips. Inspect the cache, dropped case and bench at play size.
