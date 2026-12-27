# Follow a report to the place it came from

Start from [the Windows checks](../SKILL.md). The editor and the invited preview are separate builds. Keep invitation files, reports, player words and session identifiers out of the repository and public jobs.

## Local developer test

Run `python -B Tools/fieldnotes.py play crossing` or replace `crossing` with `yard`, `a` or `b`. This opens a game window. F8 marks the current moment and pauses play. Submit a free note, an answer or both. **Just mark it** resumes without submitting text. **End test** exits without sending the draft. The local recorder saves under `Saved/Playtests/owner`. The reader prints the path to the offline map after exit.

For a repeatable control, run the editor offscreen with the barrier probe, local observation and proof case 1. The input driver walks into the pump, opens feedback, submits twice and backs up. Require one open answer and one targeted reply. Read the resulting folder with `python -B Tools/fieldnotes.py native Saved/Playtests/script/RUN`, replacing RUN with the folder name. A scripted run must stay marked as scripted.

## Invited tests

Run `python -B Tools/admission.py decline` and `python -B Tools/admission.py retry` with the editor closed. These Windows drives use a private loopback recorder and disposable data. Verify the notice, the first two wrong replies, a controller retry, a missed batch receipt, ordered replay, the two answers and the closed screen. A refusal must leave no run or request. Test the live receiver separately.

The preview target requires a fixed destination and build identifier, a valid invitation and an initial receipt. A decline must exit without starting a recording or a request. Verify a second run with a dropped receipt. Require a pause if retries fail, a single stored copy after retry, and no movement during the pause. Use a fresh invitation for a new run.

For a single test, export only the ordered rows below as a JSON array through the private operator account. Bind the run identifier as a parameter. Use pages in order for long recordings.

```sql
SELECT run, cohort, build, layout, pace, watch, seq, done, body
FROM playtest_reports WHERE run = ? ORDER BY seq
```

Run `python -B Tools/fieldnotes.py report PATH` on that file. Keep unfinished runs separate. Confirm the build, map, cohort and delivery status before interpreting an event.

## What to check

Open the report in a browser. Select a mark and compare movement intent with contact, travel and retreat. Turning alone is insufficient. Verify a possible obstruction in the matching game build at both zoom limits. A player's answer explains an expectation. It does not authorize a change. Check the original behavior again after a fix and count only comparable human runs when assessing the result.
