# Take a part home

The part you leave behind is the protection you give up on the next trip. Compare one lookout hit with a direct return through the steam. Taking the outside lane costs movement and can save the filter. Repair takes one action and consumes the raw part. This is a local gear choice, with no sale price or added death penalty.

## Play two trips

Open the route menu in a prepared standalone Development build. Choose **Salvage run** with Enter or the bottom face button. The following controller names assume the standard Xbox layout. With custom controls, use the displayed actions.

1. With an empty locker, lift the motor with E or A. Go north. Q or B sets it down so you can aim with the mouse or right stick and fire with left click or RT. Two hits send the lookout away. R or X reloads. Pick the motor back up and fit it at the intake with E or A.
2. Use E or A near the cache. Select with left or right, the D-pad or a click on a card. Q or B backs out without taking a part. Reopen, select the cartridge and use E, A or the highlighted action button. Only one part fits. F8 or View can mark the decision when local feedback is on.
3. Go south. The striped lane warns before the steam hits. If you drop the case, approach once it cools and use the B key or Y on the pad to recover it. The same control banks it at the depot. Quitting with an unbanked case gives no credit.
4. Use E or A to make the filter, then close with Q or B. Press N or D-pad right to start another trip. At the depot use the B key or Y on the pad to open the locker before lifting. Wear the filter. Repeat the direct return with the other part. This time one surge should leave the case in hand.
5. Repair the plate and wear it on another crossing. Walk the motor into one direct hit. Check the motor stays in hand and the plate is spent. A second hit should interrupt the carry. A plate does not stop steam. An unused item returns to stock when the next trip starts.

## Repeat from a clean build

Check the [Windows setup](../../../../Docs/Setup.md), restore the [private kits](../../../../Docs/Assets.md) and build the editor. Run each line separately with the game closed, no service configuration and no invitation in the checkout.

```powershell
python -B Tools/salvage.py
python -B Tools/salvage.py --controls pad --plate
python -B Tools/salvage.py --controls alternate
```

Each drive starts in the route menu. It uses simulated inputs in Unreal and a fresh test database. It cancels the first selection, opens feedback, checks a deliberate set-down and pickup, brings the first case through a spill, repairs the part, loads the next level and wears it. Compare the second hit or surge with the first. The proof folder contains both trips. Check the screenshots as well as the receipts in `pass.json`. The two-trip drive does not test a cold relaunch, a physical controller or online play.

If players keep missing the locker or cannot explain why a trip changed, test a clearer departure cue before adding another item. If the choice never changes their route, compare the cost of the outside lane with the time to recover a spill.

## Complete a supply order

Run `python -B Tools/salvage.py --orders --controls pad` on a prepared Windows checkout. This drive uses one disposable locker and four trips. It relaunches the game twice. Compare the recorded receipts with the pictures in each proof folder.

1. Repair the plate. Wear it on the next trip and let it stop a hit. Return with a cartridge and build a filter. The cooling pump should now show two lit bars. A dropped case cools in 0.60 seconds instead of 1.45 seconds.
2. Restart. Bring back the requested cartridge without wearing a filter. Try to lift the hot case, then recover it after the pump clears the steam. Bank the cartridge. Check that the locker gained one credit. Build the filter.
3. Select the spent plate. Restore it for one credit. Check that the balance returns to zero and one plate is ready.
4. Restart and equip that plate. Verify it stops a hit. The next order requests a plate. Delivering another cartridge should leave that order open.

Use a separate profile for the older build. It cannot read the new service receipt.

## Recover from a lookout hit

An unblocked hit in Salvage prevents sprinting. You can still walk, carry, shoot and reload. Wait for the stagger or reload to end and put down any load. Close the locker. Press C or D-pad left to use the one wrap you carry. A second injury needs depot care. Walk back and press the same control at the depot. Depot care refills the wrap. A new trip starts healthy.

Run the four-trip check above. Compare the wound and treated frames. The drive holds sprint while hurt, uses the mapped refit action and checks that the movement speed limit returns to sprint speed. On a trip with armor, the first hit must leave both the runner and motor alone.

## Fit a short magazine

Once the cooling pump is online, start another Salvage trip. Open the locker at the depot before lifting the motor or firing. Use X on a standard controller, R on the keyboard or click the magazine row. Choose the three-round magazine for faster shots and reloads. Switch back for five rounds. The choice lasts one trip. Each trip starts with the standard magazine.

The order check selects the short magazine on the third trip. Inspect `first-short.png`, the blocked shot, the two hits and the reload. Check the fourth trip starts with the standard magazine.
