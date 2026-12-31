# Controller and keyboard

A player should be able to finish every route with either input. Add new actions to the relevant context, give them a default position, make their prompts use the current binding and verify the outcome with each device. A server request must have the same acceptance rules regardless of its input source.

## Play

The local development launcher can open a route menu with `-WLRouteMenu`. Use the D-pad to select a route, A to play, Menu to set up controls and B to exit. Up, Down, Enter, F1 and Escape work with a keyboard. To return to the menu from a trip, open controls and press Y then A. Items banked in the locker persist. An unfinished trip ends. The menu starts no recording. The invited build has its own notice and does not use this menu.

Move with the left stick and aim with the right. Release the stick to keep the last bearing. The view stays north up. The center of each stick has an adjustable radial dead zone. The display compresses the north axis, so screen direction is converted back to the ground plane before firing. There is no automatic targeting.

| Action | Controller default | Keyboard or mouse |
| --- | --- | --- |
| Move and aim | Left and right sticks | WASD and pointer |
| Fire and reload, or switch magazine in the unlocked locker | RT and X | Left click and R |
| Zoom | D-pad up or down | Wheel |
| Sprint | LB | Shift |
| Motor, enter clinic, use a station | A | E |
| Put down a load or leave clinic | B | Q |
| Take, bank or wear the indicated item | Y | B |
| Clinic desk, taps, landing, cot | D-pad up, right, down, left | W, D, S, A |
| First or second clinic choice | X or Y | 1 or 2 |
| Refit core or treat a Salvage injury, start next trip | D-pad left or right | C or N |
| Treat or tow a partner | D-pad left or right during rescue | H or F |
| Return to depot or clinic after loss | X or Y | 1 or 2 |
| Mark a moment in an observed test | View | F8 |
| Controller setup | Menu | F1 |

In setup use left or right for the page and up or down for a row. A starts reassignment. Press a button to move the action there. If occupied, the two commands swap on this page. Menu cancels capture and always remains available. B returns to play. The game continues while adjusting controls online. The controller layouts and stick options are local to the current profile. Choosing shapes changes the labels only.

In Settings use A and X or Enter and Backspace to change values. Let go of both sticks. A small off-center signal can appear in orange. Raise the dead zone just enough for the game to read Rest. Tilt slowly and check that movement starts when you expect it. The green line shows the direction and strength the game uses. The gauges follow your stick swap and vertical aim options. Release both sticks to resume after closing Settings.

In feedback use X to cycle through the optional answers or Y to type. Choose a character with the D-pad and A. X erases, Y inserts a space and RB changes case. Menu keeps the draft, B cancels typing. Back in the form, A submits, B keeps just the mark and Menu opens the exit confirmation. Text typed on the physical keyboard remains available. A controller connected at the initial notice must see the sharing condition before playing. Declining exits.

## Extending the controls

Declare a gameplay action once in `Source/Weirline/Rules/Commands.inl` with its command, keyboard or mouse input and player method. Both input paths use that method. Stick aiming and hold or toggle sprint also handle state specific to the device. Settings stays on Menu or F1. Put each action in the appropriate pages of `Rules/Controls.cpp`. The build rejects missing gamepad commands, duplicate actions on a page and a missing Settings button. The portable tests check which actions belong on each page, both sets of labels and keyboard conflicts.

The rules in `Rules/Controls` give each device position one command per context. The gamepad emits the same inventory, shooting, aid and movement requests as the keyboard. Gameplay, a clinic visit, settings and the feedback form must not act on the same press. Clear held state on a focus change and after disconnected input. Keep routine actions available without a chord, double tap or stick click.

When equipment grows beyond direct inputs, add a navigable list and optional favorites with stable slots. Preserve movement and aim where combat remains live. Reserve explicit confirmation for committing scarce inventory. Prevent two controllers or translation layers from acting twice. Test windows, reconnection, all supported glyphs and prompts after rebinding. Run actual hardware checks before claiming support for a device, platform or storefront. A simulated input drive verifies code paths only.
