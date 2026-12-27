# Check both inputs

Read [Controller and keyboard](../../../../Docs/Controller.md). Use the standard Windows checks first. Run the keyboard controls as well as the controller drive. Report a hardware check separately from a simulated drive.

- In a clean build run `python -B Tools/dev.py crossing --visit reserve --haul spill --repeat --pad`. Check the first-person input records, steam drop, retake, bank, refit, new departure and masks. Use the resulting disposable book for the shield case.
- Try `python -B Tools/dev.py crossing --approach west --visit recount --haul detour --frames narrow --pad`. Check for readable controller prompts at the desk and on the way home.
- Run an impaired advance crossing and a rescue handoff with `--pad`. Compare the remote view with the host record. The rescue negative control sends an invalid patient request independently of the available actions.
- In an observed local playtest, mark the pump with View. Submit both a targeted response and a note using the on-screen keys. Inspect the resulting receipts. Exercises use a separate profile. Retain the original mouse and keyboard tests.
- Run `python -B Tools/controller.py --small` for the controller path and `python -B Tools/controller.py --mixed` for a keyboard adjustment between controller actions. Check the saved layout, both gauges, the return to neutral, the route picker and the two answers. Six fresh captures live with each result. Keep the local service and invitation files absent.
- The mixed drive calls the game's disconnect handler while confirming a return to the route list, confirming a feedback exit and typing a note. Verify that neither exit happens on reconnect and that both parts of the note reach the saved report. The drive does not unplug a real device.
- In the field, swap two actions, check the prompts in the other pages, close and reopen, reset to defaults and test the original actions. Check the right stick after changing zoom. Return to center, disconnect during a sprint and reconnect. Make sure a menu confirmation never lifts, releases or fires. Check the controls from launch through exit on physical devices before a platform claim.
