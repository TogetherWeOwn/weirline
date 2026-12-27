# Finish after the carrier disconnects

Both players see a single carrier. When that player vanishes, the other can pick the motor up and deliver it.

## Sub-features

- Simultaneous claims and rejection of outdated orders.
- Unexpected departure, recovery and a new connection after delivery.

## How to get to it (user POV)

For manual play run `python -B Tools/dev.py host` and open two separate `python -B Tools/dev.py join` instances. Both players try E at the pad. Close the winner's window. Move the survivor to the motor, lift it, carry it north and fit it. Join again and check the pump.

## Driving it with the yard

Use `python -B Tools/dev.py pair` with no manual host running. It creates its own host and clients and interrupts the winner. Compare the host, left, right and late logs to the [revision sequence](../../../../Docs/Network.md). Require both clients to agree on the first owner, a single release, a different finisher, two stale rejections and the final state for the late connection. Cross-check the history and result in the new `pair-` folder. Repeat with `python -B Tools/dev.py pair --impaired`. Each process must report its configured delay and loss. Keep both sets of results.

Run `python -B Tools/dev.py pair --reverse` to let the second connection claim the motor before the first sends its stale request. The second player must disconnect, the first must finish and the late arrival must have a fresh ID. Combine with `--impaired` to repeat under delay and loss. Keep the ordinary race as a separate test.

For four connected players, run `python -B Tools/dev.py pair --crew` and `python -B Tools/dev.py pair --crew --reverse --impaired`. Check the bank and gate logs as well. Each observer must keep a distinct player ID and see the same five snapshots as the server. These sessions include stationary observers. They do not measure four active players.

## Gotchas

Use `--port 17778` on every command in a session if the default UDP port 17777 is occupied. In a normal race either connection may win. The late connection is a new player. This does not verify account recovery. The test drives server requests and movement. A separate control test covers keyboard bindings. External routing remains untested. See `Tools/pair.py` and `Source/Weirline/WeirlineMatch.cpp`.
