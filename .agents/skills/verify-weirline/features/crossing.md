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

Look at pass.json, history.txt and the PNGs in each printed proof directory. Direct and advance should show warning, impact, blocked supplies, hit, retreat, timber, wide shot, empty, reload and flow. West should show the turn, shelter and rejoin without a release. Listen to yard.wav at low volume. Footsteps, contacts, the empty cue and pump should be distinct. Confirm the actions on screen match what the player can do. Recheck the ordinary walk and pair after a change to shared controls or networking.

## Read the shot

Compare the direct run at both window sizes. The lookout's incoming warning has a ring and a broken line. Only the shooter should see four white diagonal strokes on a confirmed lookout hit. Check the first hit in interrupt and the second in retreat. The objective panel should retain LOOKOUT GONE after the impact fades. The sandbags.png capture shows the supply stack. It should say BLOCKED BY SUPPLIES. Supplies and timber should each show a broken amber bar across the shot. Wide shots should show neither mark. Pull the empty trigger to see the reload key. The prompt should clear when the reload starts. In an escort run the carrier should see the retreat without a personal hit mark.

## Gotchas

Solo uses a fixed simulation step. Advance uses actual loopback timing. A rendered courier joins a server with a second, observing client. Both clients must see the same ownership and impact sequence. The host trace replays motor orders, including any forced release. It does not replay aim. Projected pixel coordinates can move impact locations slightly across viewport sizes. Do not use the fixed step for a frame rate claim or label the observer a second active courier.

## Compare sprint duration

A courier who likes quick movement might save a short sprint for the exposed gap. Try `python -B Tools/dev.py solo --sluice --pace full` and repeat with `--pace short`. Swap the order for the next person. Both runs keep the same yard, lookout, delivery, walk and top sprint speed. Carrying shortens a continuous sprint from 4.8 s to 1.7 s in the second condition. After emptying the gauge, release Shift and walk until a quarter of the reserve returns. Dropping and reclaiming the motor preserves the runner's reserve. The host chooses the rule in a shared yard. The older `--control` selects a separate speed check.

The off-screen comparison follows a single lane. Start it from the prepared root.

```powershell
python -B Tools/dev.py crossing --approach rush --pace full
python -B Tools/dev.py crossing --approach rush --pace short
```

Look for one delivery in each receipt, normal walking and top running speeds, and an earlier return to walking for a loaded courier in the short test. Check the warning, reserved energy, walking recovery and arrival pictures. A fresh run must begin fully rested. Compare each connection's observations separately in a manual network test.

Record the route, pauses, set-downs, close calls and spontaneous retries in a human test. Ask what changed the player's decision. Remove the penalty if everyone simply waits. The drive can measure the time cost and surface synchronization errors. It cannot answer whether someone wants another run.

## Bring an escort

The companion can carry the motor while the other courier draws attention and interrupts a shot. The exercise only uses a loopback host. Each client owns a different runner. A small marker distinguishes the partner and changes when they lift the motor.

```powershell
python -B Tools/dev.py crossing --approach escort
python -B Tools/dev.py crossing --approach escort --frames narrow --impaired
```

The first window renders off screen. The second player uses the movement and use keys in a headless client. Confirm both players received each cargo revision. The escort has three rounds after the two shots. The carrier moves after the first hit and has five rounds at delivery. No handoff or drop occurs. Check for the partner under the carrier label and for a restored station on the final frame. Preserve the logs if the two views differ.

## Stay for the clinic round

Keep the private Round kit in Local/Round. The basic crossing works without it. With the kit present, fit the motor, stay near the pump and press E to enter. The direction keys select a stop. Follow E for single actions. When two choices appear, use 1 or 2. Q leaves for the yard. Re-enter to pick up the same round. The night and morning are part of this encounter. No persistent time or balance changes.

Run these from a verified editor build.

```powershell
python -B Tools/dev.py crossing --visit reserve
python -B Tools/dev.py crossing --approach west --visit recount --frames narrow
python -B Tools/dev.py crossing --approach advance --visit reserve --impaired
```

Check the ward folder inside each proof. Inspect the walk, both water states, the bedside choice, the changed count, the second source and the ending. The drive presses E on a choice as a negative control and leaves and rejoins before signing. Compare two separate stereo takes. For the impaired case, require both clients to see each server decision once. The observer remains outside and cannot prove that a second person enjoyed the visit.

For the return trip, append `--haul spill` to a direct crossing with a clinic visit. Note the disposable locker ID. Close the game and start another direct visit with `--haul shield --book ID`. Compare the first drop with the second crossing. Inspect the warning, the failed early pickup, later recovery, deposit, refit and equip. Use `--haul detour` on a fresh narrow crossing. Repeat with the impaired advance and the observer. The solo and network stores are deliberately separate. Proof includes three stereo takes, simulated inputs, shared state and transfers. Compare those receipts with real locker rows on solo restart. Developer saves and test lockers never share a filename.

Use `python -B Tools/dev.py crossing --visit reserve --haul spill --repeat` for two trips in one launch. The proof presses N at the depot, checks the new motor and clinic, equips the filter from the previous delivery and opens both local route files. Only a solo return can restart this way. An equipped filter goes back into the locker at the next departure if it was never used.
