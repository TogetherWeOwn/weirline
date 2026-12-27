# Read the yard at play scale

The player can find the motor, tell whether it is carried and see when the pump is running.

## Sub-features

- Objective, distance and action prompts.
- Visible motor on the pad, on the carrier, on the ground and at the pump.

## How to get to it (user POV)

Restore the [local development kit](../../../../Docs/Assets.md). Run `python -B Tools/workshop.py` and `python -B Tools/check.py --field-kit Local/Intake/Intake.wlp` before launching. In `python -B Tools/dev.py solo`, try the [delivery](carry.md). Move the pointer and scroll both ways. Check that the view favors the aim point without rotating north. Stop near interactable objects and read the prompts.

## Driving it with the yard

Run `python -B Tools/dev.py walk --frames standard` and `python -B Tools/dev.py walk --frames narrow` separately. Open `yard-0.png`, `yard-1.png`, `yard-2.png`, `yard-3.png` and `yard-4.png` from each fresh directory. Check the motor, player, action, distance, controls and final objective at native size. Read every control and load label at the smaller size. Check that the marker clears the cap after a drop and that fit and drop are both readable at the intake. Compare `workshop` in the run receipt with the local kit digest. Exercise strafing while aiming, all compass directions, rear visibility under load, the grounded shadow and the change to the intake indicator. Pair each image with its entry in `walk.log`.

## Check aim under load

The horizontal field at rest spans 25 metres. One inward wheel step gives 23.8 metres. Both monitor shapes must show the same horizontal distance. A 40 metre view at 1280 by 800 means the camera inherited the vertical axis constraint.

Run `python -B Tools/dev.py walk --frames standard --survey`. Repeat with `narrow`. The test passes viewport coordinates through the same aiming code as mouse input. It sends a wheel event in each direction and checks the rendered camera projection against a known metre on the ground. It never moves the desktop cursor.

Inspect `look-0.png` through `look-7.png` for empty hands and `look-8.png` through `look-15.png` under load. Each set starts facing southeast and turns clockwise in 45 degree steps. The camera must keep north at the top and move slightly toward the aim point. In `strafe.png` the runner moves up while looking to the right. Check the carrier's hands, silhouette and shadows. The coordinates in `survey` are the projected pawn centre, in pixels.

## Gotchas

Headless state checks produce no image. A valid PNG can still be blank or stale. These captures do not exercise manual aiming or scrolling. Do not report those interactions from a static image. Inspect `Source/Weirline/WeirlineRunner.cpp` for camera movement and `Source/Weirline/WeirlineYard.cpp` for the site.

## Check sound

Run `python -B Tools/dev.py walk --frames standard --sound` with an available audio device. The exercise renders the local stereo generator through the engine and then zeroes the output buffer. It checks for loaded steps, a lift, a release, a coupling and more than 4,096 generated samples while the pump is on. Read `sound` in the resulting receipt. Listen to `yard.wav` in that run folder. It holds the stereo output of the yard generator from the first cue through the pump starting. It excludes device sound, other applications, microphones and downstream effects. The check rejects missing buffers, clipped samples, a missing channel and two identical channels. An ordinary frame check requests no sound.

Use normal solo play for an audible check. Approach the truck, set the motor down and back away. Compare boots on the drain with the clear lane. Fit the motor and walk south. Confirm the pump fades with distance. Joining a previously completed delivery should reveal a running pump without replaying the coupling. A successful buffer check cannot confirm what comes out of a speaker.
