# Work on Weirline

Read the task and the relevant contract first. Keep each change small enough to verify from a clean checkout. Use a separate worktree per writer. Use one engine build at a time and leave other applications alone.

| Change | Start here | Evidence |
| --- | --- | --- |
| Ownership, burden and reach | `Source/Weirline/Rules` | `python -B Tools/check.py` and a failing case that passes after the change |
| Replication, controller and movement | `WeirlineMatch`, `WeirlinePlayer`, `WeirlineRunner` | Editor build and [network proof](Docs/Network.md) |
| Presentation and map | `WeirlineHUD.cpp`, `WeirlineYard.cpp` | `walk --frames narrow` and `walk --frames standard`, inspect both sets |
| Build environment | [Setup](Docs/Setup.md), `Tools/dev.py` | A clean machine check, engine revision and actual exit status |
| Asset batch | [Asset intake](Docs/Assets.md) | Decision record, private restore, negative cases and clean checkout |

## Decisions

- A controller requests an action. Only the server changes shared state. Derive position and identity from the connection. Preserve solo play. Keep rules independent of the engine.
- A proposed feature needs a player benefit, a fit with the game, a small comparison, a cost and a result that would change the decision. An experiment can be removed.
- Keep public files original and self-contained. Do not include outside titles, reference materials, unpublished story notes, raw art, user files, identity records, keys or endpoint configuration in commits, logs, branch names or tickets.
- Keep public CI independent of the engine, machine-specific paths and credentials. Do not run contributions on a personal development machine without reviewing them first. Never point a public workflow at a private runner.
- No merge, deployment, purchase, global configuration change or release follows from a successful test. Preserve the requested branch and existing checks.

## Handoff

Report the commit, commands, observed outcomes, unresolved checks and the exact way to reproduce the next step. A passing portable test is evidence for its own behavior only. Record live multiplayer and visual tests separately.
