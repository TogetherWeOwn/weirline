# Weirline

Travel out from Ropewalk, gather parts and decide how far you can take a load before you need to get it home. Open the middle span, bring up the condenser, and get back from the pressure vault with its heart. Trade the service key at the slipway to reach the headland. Three receivers feed the great lens above the northern cliffs.

The game uses Unreal Engine 5.9 for Windows. Game and dedicated server run the same C++20 simulation at 30 ticks per second. A crew has up to four people. One host owns the camp and all field interactions. Play solo or test with a crew on the same machine.

## Play

Move with WASD or the left stick. Aim with the mouse or right stick. E or A uses the nearest service. The chart opens with M or View, the pack with Tab or Y. F1 or Menu opens controls and settings. Escape or B closes a panel or interrupts an action. Get the braided line and scrap east of the hoist. Bring them to the Ropewalk hoist and wait for the transfer. Spend the parts at the machine bench to open the crossing. Only secured goods stay in the locker when you leave.

Use the field pack or locker to select an outfit and weapon in town. Track a signed job or recipe to follow its missing parts. A near-empty magazine can still get you home if you break line of sight. A flare calls a rescue skiff in the lowlands or at the coast, outside shelter. Keep still for five seconds. Movement or injury interrupts the call and leaves the flare in your pack.

In a boss fight, the arrow between health and ammunition points toward the boss. The timer shows when the marked areas will be hit. **Dodge** means you are inside one. Move until it reads **Impact** and stay outside the circles until the blow lands. Nearby controls and work progress move below the timer. Solid cover breaks sight of the boss.

The harbor lights tell you how many receivers are operating. The Lamplighter marks three danger circles. Cross the line between them before they fire. During squalls, clear the amber bands on the ground or shelter at a harbor. Keep a diving helmet in the pack to take less damage from harpoons and lightning.

## High basin

Deliver the amber coil for Mist clearance. At the machine bench sew a coat from three linen and one braided line. Pack it with charcoal, broth and extra ammunition. Board at the slipway. Tram stops shelter you from the cold. A lit stove warms the crew for 90 seconds. The pressure timer keeps running when you open a menu.

Clear a route north from the glacial well before you start the pump. You have 17 seconds to finish charging the array at High Signal. Carry a heater for nine extra seconds. A crewmate can work the array even if the runner has to leave. If time runs out, try the pump again.

After the charge, take the summit tram to approach the Auger from the north. Step across its line before the ice breaks. Collect its battery at the drill spindle and extract. If the battery is lost, the refrigerated case nearby holds one spare per shift.

## Tollwater

Deliver the cold cell to open South Quay at the slipway. Pack a porcelain fuse to disconnect each breaker in one second. On the chart, select **Passages** to mark the canal, arcade and freight breakers. The **All rails safe** indicator appears when the third breaker goes dark.

At the weighbridge, step back from the Weighmaster's three impact marks. Defeat it and take the freight seal from the bonded safe. Head south to the Dispatch hoist. Deliver the banked seal under **Freight release** to open East Dispatch.

If you wake up in the clinic, follow **Recover gear**. At the slipway, look for **Your pack** beside the landing. The marker follows your pack even when a crewmate picks it up. You can collect it from them or let them bank it.

If you lose the seal, check the crew and their packs first. A new shift clears abandoned packs. If the safe is empty and nobody has the seal, bring everyone home and bank all cargo. At the home locker, open **Shift** and confirm **Next shift**. The safe refills, all three rails turn on and the Weighmaster returns.

## Graving Dock

Take **A faster lift** at a contract board. Choose **East Dispatch** at the slipway and use the steps east of the broker. The gate locker has the same contents as the home locker.

Use the central walkway to drain the west bay for a bronze cam and the east bay for a drive spindle. Draining either side floods the other. Wait until everyone is on dry ground before switching sides. Carry a pump oiler for a quiet diversion and cork gaiters to move faster in water. You can bank one part at a hoist and take it out at the gate locker on your return.

After a loss, look for a dropped pack or check with your crew first. If a part is gone for the shift, leave the other part in storage. Bring everyone home, bank all packs and start the next shift from the locker. The missing part will be back in its bay. Stored and fitted parts stay where you left them.

The Riveter guards the press to the north. Dodge between the central strike and its four corners. Fit the cam on the left and the spindle on the right, in either order. The crew keeps each fitted part if you leave or start another shift. After a shift change both bays fill and the Riveter returns.

Take the regulator from the press and bank it at the crane hoist to the east. Deliver it at a board to earn 875 marks and a rescue sling. Every hoist now takes 0.8 seconds less. With Boat drill, extraction takes 1.2 seconds.

## Fieldwork

Open the contract board and choose Fieldwork. The crew earns pay for surveying, emptying cases and hunting. Pick a line to track its area. Each job pays once per shift. The field pack shows the same progress while away. Stand still at a survey tripod to record a reading. The sound draws nearby patrols. If you move or take a hit, try again.

The Training tab at a board shows which lessons your renown has unlocked. Spend marks to train the whole crew. Fieldwork resets when the crew starts a new shift at home. Training and settlement upgrades stay with the crew.

## Build and test

Run `python -B Tools/check.py` in a clean checkout with Python 3.11 or later and a current C++20 compiler. The checks take a new character from Ropewalk through both machine rooms, the headland, High Basin, Tollwater and Graving Dock. Separate tests cover lost packs, crew departures and interrupted saves. Use `--sanitize` with Clang on Linux. See [Setup](Docs/Setup.md) for Windows builds and private art.

Use a game and server from the same build. Crew protocol 13 sends the original attack point to both players. Older clients need a matching older server. This change keeps the existing campaign saves.

Field tests with local processes check the shared simulation and the network protocol. Public hosting, account identity and long-distance connections need separate verification.
