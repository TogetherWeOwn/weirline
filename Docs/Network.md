# Network contract

The game mode selects an unoccupied position on the loading pad. The entry map also has its own starting point outside pickup range. It is never a yard spawn.

A run owns one motor. Its location is one of three values. On the ground it has a position. In transit it has a carrier and a fallback position. Once fitted it has the player who completed the delivery.

The server accepts an action and the revision the player saw. The owning controller supplies identity and the server pawn supplies position. The client cannot choose an owner, a location or a reward. Every successful transition increments the revision. A stale order has no effect. Releasing an already released item has no effect.

The game mode owns the C++ state on the game thread. The game state replicates a single serialized snapshot. The HUD, visible parcel, pack and speed all consume that snapshot. Player IDs are valid for one run only.

## Exercise it

Run `python -B Tools/dev.py pair` after an editor build. The tool reserves no public endpoint. It starts a loopback-only server in the editor executable, opens two headless game clients, then stops the winning client abruptly. Only processes started by the test are stopped. The same normal server RPCs handle manual and test input. Probe controls are excluded from shipping builds.

| Revision | Expected state | Required evidence |
| --- | --- | --- |
| 0 | Motor at loading pad | Server starts and first client connects |
| 1 | Held by one player | Both clients agree on the winner. Second claim at revision 0 fails |
| 2 | On ground | Carrier disappears. Survivor sees the same position as the server |
| 3 | Held by survivor | Survivor actually walks into reach and takes it |
| 4 | Fitted at pump | Survivor walks to the pump. Replayed install fails. A new client sees the final state |

Read `Saved/Proof/pair-*/pass.json` from the run just completed, the exit code and the host and client logs together. The test stops on missing observations, contradictory identities, an extra delivery or a timeout. The fixtures in `Tests/test_pair.py` check that the verifier rejects broken evidence. They cannot prove an engine run.

## Fill the four starting positions

Use `python -B Tools/dev.py pair --crew`. Two observers join before the two claimants. The host, both observers and both claimants run together until all four players see the same carrier. The carrier leaves. Each observer must see every revision in order, and neither can share an identity with either claimant or with the new arrival. The second claimant may arrive with the motor already held. The original two-client race remains a separate test.

Repeat with `--crew --reverse --impaired` to change the claimant order and simulate a poor connection. These are local game processes. Observers track the replicated motor and stay on the pad. Their receipts say nothing about human coordination, rendering performance or four players moving at once.

## Delay and packet loss

Run `python -B Tools/dev.py pair --impaired` separately. It requests a 65 ms outgoing delay and a 2 percent outgoing loss probability in each process. The host, both original clients and the late arrival must each log both settings. A command line alone proves nothing. Record the results of both runs, including any failures. The same outcomes must hold with either winner.

These values are a test case. They are not measurements of round-trip time or how many packets were actually lost. Use a packet trace to answer those questions. A successful simulated run cannot establish internet performance.

Run `python -B Tools/dev.py pair --reverse` to let the second connection claim the motor before the first sends its stale request. The second player must disconnect, the first must finish and the late arrival must have a fresh ID. Combine with `--impaired` to repeat under delay and loss. Keep the ordinary race as a separate test.

## Reproduce a decision

The host records the actor, observed revision, action, server position and outcome for each order that reaches the rules. A carrier release records the leaving actor and last known position. Each change emits a snapshot. The pair check writes these events to `history.txt`, stops the engine processes and feeds only the inputs into a clean instance of the same C++ rules. It requires the outcomes, transitions, reasons and positions to match in order. A failure produces no pass record.

To investigate separately, check out the matching commit and supply the recorded path.

```powershell
python -B Tools/check.py --trace Saved/Proof/pair-EXAMPLE/history.txt
```

A replay compares the recorded decisions. It cannot prove the origin of the file, recover unrecorded actions, detect a cleanly truncated final segment or reconstruct movement between requests. The live test separately requires the final revision and rejection of the repeated delivery. Keep all logs local.

## Boundaries for future changes

- Add loss, rescue and recovery as explicit server transitions. Moving a player or a container must preserve the applicable ownership and access rules.
- Give persistent items durable IDs and represent transfers with a unique request ID. A transfer across servers needs durable, atomic recording and a recovery test before it can move anything valuable.
- Treat authentication, session discovery, authorization across regions, measured latency on real networks and saved progression as separate milestones. Local IP transport cannot prove any of them.
- Keep accounts, secrets and deployment settings out of clients. Keep the game server authoritative even if matchmaking or persistence later uses another service.

## Station practice

`--station aid`, `--station protected` and `--station contested` select one prepared incident instead of the lookout. In a network game the first courier is the subject. In solo play a stand-in fills that role. The host derives player identity, position and crew membership. A client sends the requested action and last observed incident revision. The motor retains a separate revision, while both sets of actions check the same server-side hands. Actions that fail leave both revisions unchanged.

An incident keeps the loss region even at the pump. The body and a detached pack may travel separately. Admission and deposit are separate transitions. Only the original connected owner can choose a return point. This tests immediate return and custody in a single match. It supplies no account continuity, health balance or durable storage. See [the station drive](../.agents/skills/verify-weirline/features/recovery.md) for controlled departures and late arrival.

A station drive saves the host's interleaved commands, outcomes, releases and snapshots as `station.txt`. A separate C++ process receives only the opening condition and command inputs. It must reproduce every decision and both sets of snapshots. For a second check use `python -B Tools/check.py --station-trace Saved/Proof/EXAMPLE/station.txt`. A lost or duplicated accepted action normally changes the next snapshot. Replay alone cannot detect an omitted rejected request or determine that two players saw the same thing. The drive also checks the expected actions, denials, replies and client views.
