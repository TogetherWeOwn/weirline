# Read the yard at play scale

The player can find the motor, tell whether it is carried and see when the pump is running.

## Sub-features

- Objective, distance and action prompts.
- Visible motor on the pad, on the carrier, on the ground and at the pump.

## How to get to it (user POV)

Restore the [local development kit](../../../../Docs/Assets.md). Run `python -B Tools/workshop.py` and `python -B Tools/check.py --field-kit Local/Intake/Intake.wlp` before launching. In `python -B Tools/dev.py solo`, try the [delivery](carry.md). Move the pointer and scroll both ways. Check that the view favors the aim point without rotating north. Stop near interactable objects and read the prompts.

## Driving it with the yard

Run `python -B Tools/dev.py walk --frames standard` and `python -B Tools/dev.py walk --frames narrow` separately. Open `yard-0.png`, `yard-1.png`, `yard-2.png` and `yard-4.png` from each fresh directory. Check the motor, player, action, distance, controls and final objective at native size. Compare both sizes for clipped text, overlap and ambiguity. Compare `workshop` in the run receipt with the local kit digest. Exercise strafing while aiming, all compass directions, rear visibility under load, the grounded shadow and the change to the intake indicator. Pair each image with its entry in `walk.log`.

## Gotchas

Headless state checks produce no image. A valid PNG can still be blank or stale. These captures do not exercise manual aiming or scrolling. Do not report those interactions from a static image. Inspect `Source/Weirline/WeirlineRunner.cpp` for camera movement and `Source/Weirline/WeirlineYard.cpp` for the site.
