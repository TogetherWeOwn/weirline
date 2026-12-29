# Weirline

Travel out from Ropewalk, gather parts and decide how far you can take a load before you need to get it home. Open the middle span, bring up the condenser, and get back from the pressure vault with its heart.

The game uses Unreal Engine 5.9 for Windows. Game and dedicated server run the same C++20 simulation at 30 ticks per second. A crew has up to four people. One host owns the camp and all field interactions. Play solo or test with a crew on the same machine.

## Play

Move with WASD or the left stick. Aim with the mouse or right stick. E or A uses the nearest service. The chart opens with M or View, the pack with Tab or Y. Escape or Menu shows the controls and settings. Get the braided line and scrap east of the hoist. Bring them to the Ropewalk hoist and wait for the transfer. Spend the parts at the machine bench to open the crossing. Only secured goods stay in the locker when you leave.

## Build and test

Run `python -B Tools/check.py` in a clean checkout with Python 3.11 or later and a current C++20 compiler. The checks include a trip from an empty locker to a working turbine using regular movement and inventory commands. Use `--sanitize` with Clang on Linux. See [Setup](Docs/Setup.md) for Windows builds and private art.

Field tests with local processes check the shared simulation and the network protocol. Public hosting, account identity and long-distance connections need separate verification.
