# Weirline feature map

Choose the player or developer action. Paths are relative to the project root. Every yard drive starts a fresh local session in the intake yard. Use a fresh profile for each drive. A salvage drive shares one disposable locker between its two trips. Use the [launch and evidence procedure](../SKILL.md). Exercise all routes a change affects.

| Action | Recipe | Entry point | Start in the code |
| --- | --- | --- | --- |
| Play with a controller | [Gamepad](controller.md) | `python -B Tools/dev.py crossing --pad` | `Source/Weirline/WeirlinePadInput.cpp` |
| Save a part and spend it on a second trip | [Salvage](salvage.md) | `python -B Tools/salvage.py` | `Source/Weirline/WeirlineSalvage.cpp` |
| Lift, sprint, drop and deliver | [Carry](carry.md) | `python -B Tools/dev.py walk` | `Source/Weirline/WeirlinePlayer.cpp` |
| Claim an item, lose a carrier and join late | [Recovery](recovery.md) | `python -B Tools/dev.py pair` | `Source/Weirline/WeirlineMatch.cpp` |
| Read the load, objective and station | [Presentation](view.md) | `python -B Tools/dev.py walk --frames standard` | `Source/Weirline/WeirlineHUD.cpp` |
| Fight or carry past the lookout | [Crossing](crossing.md) | `python -B Tools/dev.py crossing` | `Source/Weirline/WeirlineCrossingProbe.cpp` |
| Aid a courier and recover a pack | [Station](recovery.md) | `python -B Tools/dev.py relief` | `Source/Weirline/WeirlineReliefProbe.cpp` |
| Restore the allowed project files | [Content](content.md) | `python -B Tools/depot.py --verify` | `Tools/depot.py` |
| Mark a moment and replay a report | [Playtest](playtest.md) | `python -B Tools/fieldnotes.py play yard` | `Tools/fieldnotes.py` |

For rules alone run `python -B Tools/check.py` under Windows or Linux. Update the recipe when an interaction changes and repeat it from a clean start. Keep a failed interaction visible until the cause is understood.
