# Asset intake

The game builds from code and built-in primitives. A prototype, a favorable comment or a presentation file gives no permission to ship an asset. Start with an empty list. Keep editable originals and engine imports private.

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
