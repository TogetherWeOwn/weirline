# Cross the yard

Choose between a shorter exposed route and a longer route behind cover. The crossing needs both [private candidate kits](../../../../Docs/Assets.md). Keep the original delivery available as a control.

## Sub-features

- A courier has to set the motor down to fire. Cover stops a shot. The lookout briefly holds a fixed point before firing.
- A hit interrupts a carry. Until recovery or reload ends the lift prompt should disappear. The same motor can be collected once.
- Two direct hits cause a retreat. A spent trigger sounds different from the normal return. The west route allows delivery with all five rounds.

## How to get to it (user POV)

Open `python -B Tools/dev.py solo --sluice`. Lift with E. Take the straight lane north and stop as the ring closes. Try to lift immediately after a hit. Watch the recovery bar. Aim with the mouse, fire with a left click and reload with R. Pick up the motor and deliver it at the pump.

On a fresh run, sprint north. Turn left at the opening between the stacks, cross behind the long barrier, then cut right above it. Watch the lock point and move away from the shot. Compare your ammunition and whether you had to stop. Use Q to set down a load voluntarily.

## Driving it with the yard

From the same clean build, after the doctor, run these separately.

```powershell
python -B Tools/dev.py crossing --approach direct
python -B Tools/dev.py crossing --approach west
python -B Tools/dev.py crossing --approach direct --frames narrow
python -B Tools/dev.py crossing --approach west --frames narrow
python -B Tools/dev.py crossing --approach advance
python -B Tools/dev.py crossing --approach advance --impaired
```

Look at pass.json, history.txt and the PNGs in each printed proof directory. Direct and advance should show warning, impact, blocked sandbags, hit, retreat, timber, wide shot, empty, reload and flow. West should show the turn, shelter and rejoin without a release. Listen to yard.wav at low volume. Footsteps, contacts, the empty cue and pump should be distinct. Confirm the actions on screen match what the player can do. Recheck the ordinary walk and pair after a change to shared controls or networking.

## Gotchas

Solo uses a fixed simulation step. Advance uses actual loopback timing. A rendered courier joins a server with a second, observing client. Both clients must see the same ownership and impact sequence. The host trace replays motor orders, including any forced release. It does not replay aim. Projected pixel coordinates can move impact locations slightly across viewport sizes. Do not use the fixed step for a frame rate claim or label the observer a second active courier.
