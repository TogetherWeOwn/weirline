# Weirline

Travel out from Ropewalk, gather parts and decide how far you can take a load before you need to get it home. Open the middle span, bring up the condenser, and get back from the pressure vault with its heart. Trade the service key at the slipway to reach the headland. Three receivers feed the great lens above the northern cliffs.

The game uses Unreal Engine 5.9 for Windows. Game and dedicated server run the same C++20 simulation at 30 ticks per second. A crew has up to four people. One host owns the camp and all field interactions. Play solo or test with a crew on the same machine.

## Play

Move with WASD or the left stick. Aim with the mouse or right stick. E or A uses the nearest service. The chart opens with M or View, the pack with Tab or Y. F1 or Menu opens controls and settings. Escape or B closes a panel or interrupts an action. Get the braided line and scrap east of the hoist. Bring them to the Ropewalk hoist and wait for the transfer. Spend the parts at the machine bench to open the crossing. Only secured goods stay in the locker when you leave.

Use the field pack or locker to select an outfit and weapon in town. Track a signed job or recipe to follow its missing parts. A near-empty magazine can still get you home if you break line of sight. A flare calls a rescue skiff in the lowlands or at the coast, outside shelter. Keep still for five seconds. Movement or injury interrupts the call and leaves the flare in your pack.

The harbor lights tell you how many receivers are operating. The Lamplighter marks three danger circles. Cross the line between them before they fire. During squalls, clear the amber bands on the ground or shelter at a harbor. Keep a diving helmet in the pack to take less damage from harpoons and lightning.

## High basin

Deliver the amber coil for Mist clearance. At the machine bench sew a coat from three linen and one braided line. Pack it with charcoal, broth and extra ammunition. Board at the slipway. Tram stops shelter you from the cold. A lit stove warms the crew for 90 seconds. The pressure timer keeps running when you open a menu.

Clear a route north from the glacial well before you start the pump. You have 17 seconds to finish charging the array at High Signal. Carry a heater for nine extra seconds. A crewmate can work the array even if the runner has to leave. If time runs out, try the pump again.

After the charge, take the summit tram to approach the Auger from the north. Step across its line before the ice breaks. Collect its battery at the drill spindle and extract. If the battery is lost, the refrigerated case nearby holds one spare per shift.

## Fieldwork

Open the contract board and choose Fieldwork. The crew earns pay for surveying, emptying cases and hunting. Pick a line to track its area. Each job pays once per shift. The field pack shows the same progress while away. Stand still at a survey tripod to record a reading. The sound draws nearby patrols. If you move or take a hit, try again.

The Training tab at a board shows which lessons your renown has unlocked. Spend marks to train the whole crew. Fieldwork resets when the crew starts a new shift at home. Training and settlement upgrades stay with the crew.

## Build and test

Run `python -B Tools/check.py` in a clean checkout with Python 3.11 or later and a current C++20 compiler. The checks include a trip from an empty locker through both machine rooms, the headland and the high basin with regular movement and inventory commands. Losing a pack, leaving a crew and interrupted saves have separate checks. Use `--sanitize` with Clang on Linux. See [Setup](Docs/Setup.md) for Windows builds and private art.

Field tests with local processes check the shared simulation and the network protocol. Public hosting, account identity and long-distance connections need separate verification.
