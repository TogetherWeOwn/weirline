# Carry the motor

A solo player can set the motor down on the way north and pick it up again.

## Sub-features

- Lift at the loading pad, sprint under load and try to install too early.
- Drop, reclaim, walk to the station and fit the motor.

## How to get to it (user POV)

Open `python -B Tools/dev.py solo`. Press E near the motor. Hold W and left Shift towards the pump. Release both inside the marked lane, away from the station. E should ask you to move closer. Q sets the motor down. Take it with E, walk north with W and use E within reach of the pump.

## Driving it with the yard

Run `python -B Tools/dev.py walk`, then `python -B Tools/dev.py walk --control`. Check each `walk.log` for the key presses, releases, rejected early delivery and final revision 4. Compare `pass.json`. The target sprint speeds are 375 and 540 cm/s. Walking stays at 300 cm/s. Check the replayed history and that the run ended.

## Gotchas

This sends simulated keys to the game controller. It does not exercise OS focus or hardware. Check `Source/Weirline/WeirlineProbe.cpp` and `Tools/walk.py` for the drive and `Source/Weirline/Rules/Run.cpp` for outcomes. The speed comparison alone cannot establish whether carrying is fun.
