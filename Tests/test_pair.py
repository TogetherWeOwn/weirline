from contextlib import contextmanager, nullcontext
from pathlib import Path
from queue import Queue
import sys
from tempfile import TemporaryDirectory
from threading import Thread
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import drivers
import pair
from pair import verify


def capture():
    return {
        "host": [
            "WL state rev=0 phase=0 player=-1 x=-950 y=0 event=start",
            "WL order player=13 action=0 seen=0 x=-1042 y=92 result=0",
            "WL state rev=1 phase=1 player=13 x=0 y=0 event=order",
            "WL order player=12 action=0 seen=0 x=-858 y=92 result=1",
            "WL release player=13 x=-1042 y=92",
            "WL state rev=2 phase=0 player=-1 x=-1042 y=92 event=release",
            "WL order player=12 action=0 seen=2 x=-1020 y=92 result=0",
            "WL state rev=3 phase=1 player=12 x=0 y=0 event=order",
            "WL order player=12 action=2 seen=3 x=878 y=4 result=0",
            "WL state rev=4 phase=2 player=12 x=950 y=0 event=order",
            "WL order player=12 action=2 seen=3 x=882 y=4 result=1",
        ],
        "left": [
            "WL view self=12 rev=0 phase=0 player=-1 x=-950 y=0",
            "WL view self=12 rev=1 phase=1 player=13 x=0 y=0",
            "WL reply result=1",
            "WL view self=12 rev=2 phase=0 player=-1 x=-1042 y=92",
            "WL view self=12 rev=3 phase=1 player=12 x=0 y=0",
            "WL view self=12 rev=4 phase=2 player=12 x=950 y=0",
            "WL reply result=1",
        ],
        "right": ["WL view self=13 rev=1 phase=1 player=13 x=0 y=0"],
        "late": ["WL view self=14 rev=4 phase=2 player=12 x=950 y=0"],
    }


class TraceReader(unittest.TestCase):
    def test_valid_trace(self):
        proof = verify(capture())
        self.assertEqual((proof["winner"], proof["delivered_by"]), ("right", "left"))

    def test_delay_and_loss_must_be_confirmed_by_every_process(self):
        def impaired():
            lines = capture()
            for rows in lines.values():
                rows[:0] = ["LogNet: PktLag set to 65", "LogNet: PktLoss set to 2"]
            return lines

        self.assertEqual(verify(impaired(), True)["simulation_requested"], {"PktLag": 65, "PktLoss": 2})
        with self.assertRaises(RuntimeError):
            verify(impaired())
        with self.assertRaises(RuntimeError):
            verify(capture(), True)
        for role in capture():
            with self.subTest(role=role):
                lines = impaired()
                lines[role][1] = "Command line: -PktLag=65 -PktLoss=2"
                with self.assertRaises(RuntimeError):
                    verify(lines, True)
                lines = impaired()
                lines[role].append("LogNet: PktLag set to 0")
                with self.assertRaises(RuntimeError):
                    verify(lines, True)

    def test_reject_partial_or_contradictory_evidence(self):
        for role, index, before, after in (
            ("host", 10, "result=1", "result=0"),
            ("host", 4, "player=13", "player=12"),
            ("host", 5, "release", "order"),
            ("late", 0, "self=14", "self=12"),
            ("left", 3, "x=-1042", "x=-950"),
            ("right", 0, "player=13", "player=12"),
            ("left", -1, "result=1", "result=0"),
            ("late", 0, "rev=4", "rev=1"),
        ):
            with self.subTest(role=role, line=index):
                lines = capture()
                lines[role][index] = lines[role][index].replace(before, after)
                with self.assertRaises(RuntimeError):
                    verify(lines)

    def test_reject_duplicate_and_missing_states(self):
        for actor in ("host", "left", "right", "late"):
            with self.subTest(actor=actor):
                lines = capture()
                lines[actor].clear()
                with self.assertRaises(RuntimeError):
                    verify(lines)
        lines = capture()
        lines["host"].append(lines["host"][-2])
        with self.assertRaises(RuntimeError):
            verify(lines)

    def test_faults_in_any_process_override_a_complete_delivery(self):
        for role in capture():
            for fault in ("LogEnhancedInput: Error: Null player input",
                          "LogHttpListener: Error: Unable to bind",
                          "LogNetPackageMap: Warning: FNetGUIDCache::SupportsObject: BoxComponent /Engine/Maps/Entry.WeirlineYard.Ground NOT Supported."):
                with self.subTest(role=role, fault=fault):
                    lines = capture()
                    lines[role].append(fault)
                    with self.assertRaises(RuntimeError):
                        verify(lines)

    def test_reverse_requires_the_second_connection_to_win(self):
        lines = capture()
        self.assertEqual(verify(lines, reverse=True)["winner"], "right")
        lines["left"], lines["right"] = lines["right"], lines["left"]
        self.assertEqual(verify(lines)["winner"], "left")
        with self.assertRaisesRegex(RuntimeError, "second connection"):
            verify(lines, reverse=True)

    def test_late_arrival_has_a_new_identity(self):
        for who in ("12", "13"):
            with self.subTest(player=who):
                lines = capture()
                lines["late"][0] = lines["late"][0].replace("self=14", f"self={who}")
                with self.assertRaisesRegex(RuntimeError, "late joiner"):
                    verify(lines)

    def test_both_claimants_start_at_distinct_pad_positions(self):
        for bad in ("x=55 y=79", "x=-1042 y=92"):
            lines = capture()
            lines["host"][3] = lines["host"][3].replace("x=-858 y=92", bad)
            with self.subTest(where=bad), self.assertRaisesRegex(RuntimeError, "loading pad"):
                verify(lines)


def crew_trace():
    lines = capture()
    for name, player in (("bank", 15), ("gate", 16)):
        lines[name] = [row.replace("self=12", f"self={player}") for row in lines["left"] if "WL view" in row]
    return lines


class Child:
    def __init__(self, rows=(), *, ignores_terminate=False):
        self.rows = Queue()
        for row in rows:
            self.rows.put((row + "\n").encode())
        self.stdout = nullcontext(self.read_stdout())
        self.returncode = None
        self.ignores_terminate = ignores_terminate
        self.terminations = 0
        self.kills = 0
        self.reaped = False

    def read_stdout(self):
        for row in iter(self.rows.get, None):
            if isinstance(row, OSError):
                raise row
            yield row

    def poll(self):
        return self.returncode

    def exit(self, code):
        self.returncode = code
        self.rows.put(None)

    def terminate(self):
        self.terminations += 1
        if not self.ignores_terminate:
            self.exit(-15)

    def kill(self):
        self.kills += 1
        self.exit(-9)

    def wait(self, *, timeout):
        if self.returncode is None:
            raise drivers.sp.TimeoutExpired("fixture child", timeout)
        self.reaped = True
        return self.returncode


@contextmanager
def fake_processes(*children):
    threads = []

    def reader(**kwargs):
        thread = Thread(**kwargs)
        threads.append(thread)
        return thread

    try:
        with (
            patch.object(drivers.socket, "socket"),
            patch.object(drivers, "start_editor", return_value=["fixture child"]),
            patch.object(drivers.sp, "BELOW_NORMAL_PRIORITY_CLASS", 0, create=True),
            patch.object(drivers.sp, "Popen", side_effect=children),
            patch.object(drivers.threading, "Thread", side_effect=reader),
        ):
            yield
    finally:
        for child in children:
            if child.poll() is None:
                child.exit(0)
        for thread in threads:
            thread.join(timeout=5)


class PairRun(unittest.TestCase):
    def test_trace_includes_output_after_the_last_snapshot(self):
        fault = "LogNet: Error: lost connection"
        for case in ("valid", "early fault", "late fault", "fault at stop", "duplicate"):
            with self.subTest(case=case), TemporaryDirectory() as work:
                root = Path(work)
                lines = capture()
                lines["host"].insert(0, "listening on port 17777")
                if case == "early fault":
                    lines["late"].insert(0, fault)
                elif case == "late fault":
                    lines["late"].append(fault)
                elif case == "duplicate":
                    lines["late"].extend(lines["late"][:1])
                children = [Child(rows) for rows in lines.values()]
                late = children[-1]

                def stop_late():
                    if case == "fault at stop":
                        late.rows.put((fault + "\n").encode())
                    Child.terminate(late)

                with (
                    fake_processes(*children),
                    patch.object(late, "terminate", side_effect=stop_late),
                    patch.object(pair, "ROOT", root),
                    patch.object(pair.build_info, "verified", return_value={}),
                    patch.object(pair, "rules", return_value=6) as replay,
                    patch.object(pair.sp, "check_output", return_value="fixture\n"),
                ):
                    if case == "valid":
                        pair.exercise(root, {}, 17777, False)
                        replay.assert_called_once()
                    else:
                        reason = "late joiner" if case == "duplicate" else "Runtime fault in late"
                        with self.assertRaisesRegex(RuntimeError, reason):
                            pair.exercise(root, {}, 17777, False)
                        replay.assert_not_called()
                    self.assertTrue(all(child.reaped for child in children))
                self.assertEqual(bool(list(root.glob("Saved/Proof/pair-*/pass.json"))), case == "valid")
                stdout, = root.glob("Saved/Proof/pair-*/late.stdout")
                self.assertEqual(fault in stdout.read_text(), "fault" in case)

    def test_incomplete_stdout_after_the_last_snapshot_cannot_pass(self):
        lines = capture()
        lines["host"].insert(0, "listening on port 17777")
        children = [Child(rows) for rows in lines.values()]
        error = OSError("fixture stdout failure")
        children[-1].rows.put(error)
        with TemporaryDirectory() as work:
            root = Path(work)
            with (
                fake_processes(*children),
                patch.object(drivers.threading, "excepthook") as reader_failure,
                patch.object(pair, "ROOT", root),
                patch.object(pair.build_info, "verified", return_value={}),
                patch.object(pair, "rules", return_value=6) as replay,
                patch.object(pair.sp, "check_output", return_value="fixture\n"),
            ):
                with self.assertRaisesRegex(RuntimeError, "Incomplete stdout for late"):
                    pair.exercise(root, {}, 17777, False)
                replay.assert_not_called()
                self.assertTrue(all(child.reaped for child in children))
                reader_failure.assert_called_once()
                self.assertIs(reader_failure.call_args.args[0].exc_value, error)
            self.assertFalse(list(root.glob("Saved/Proof/pair-*/pass.json")))


class DriverCleanup(unittest.TestCase):
    def test_timed_out_child_is_reaped_without_masking_the_interruption(self):
        ready = ["listening on port 17777", "WL state rev=0 phase=0"]
        for explicit in (False, True):
            host, sibling = Child(ready), Child()
            stuck = Child(ignores_terminate=True)
            interrupt = KeyboardInterrupt("fixture interruption")
            expected = drivers.sp.TimeoutExpired if explicit else KeyboardInterrupt
            with self.subTest(explicit=explicit), TemporaryDirectory() as work, fake_processes(host, sibling, stuck):
                folder = Path(work)
                with self.assertRaises(expected) as raised:
                    with drivers.crew(folder, {}, 17777, folder, False) as game:
                        game.launch("sibling")
                        game.launch("stuck")
                        if explicit:
                            game.stop("stuck")
                        raise interrupt
                if not explicit:
                    self.assertIs(raised.exception, interrupt)
                self.assertEqual((stuck.terminations, stuck.kills, stuck.returncode), (1, 1, -9))
                self.assertTrue(all(child.reaped for child in (host, sibling, stuck)))
                self.assertEqual((host.terminations, sibling.terminations), (1, 1))

    def test_normal_finish_and_explicit_stop_need_no_escalation(self):
        host = Child(["listening on port 17777", "WL state rev=0 phase=0"])
        complete, leaving, witness = Child(), Child(), Child(["WL witness ready"])
        with TemporaryDirectory() as work, fake_processes(host, complete, leaving, witness):
            folder = Path(work)
            with drivers.crew(folder, {}, 17777, folder, False) as game:
                game.launch("complete")
                complete.exit(0)
                game.finish("complete")
                game.launch("leaving")
                game.stop("leaving")
                game.launch("witness")
                game.until("witness", lambda: game.has("witness", "ready"))
            self.assertTrue(all(child.reaped for child in (host, complete, leaving, witness)))
            self.assertEqual(complete.terminations, 0)
            self.assertEqual(leaving.terminations, 1)
            self.assertEqual(sum(child.kills for child in (host, complete, leaving, witness)), 0)


class CrewReader(unittest.TestCase):
    def test_four_connected_players_and_a_new_arrival(self):
        proof = verify(crew_trace(), crew=True)
        self.assertEqual(proof["crew"], {"bank": 15, "gate": 16})
        self.assertEqual(proof["delivered_by"], "left")
        with self.assertRaises(RuntimeError):
            verify(capture(), crew=True)
        with self.assertRaises(RuntimeError):
            verify(crew_trace())

    def test_every_witness_must_observe_the_same_transfer(self):
        for who in ("bank", "gate"):
            for changed in ("self=13", "phase=1", "x=-858", "player=15", ""):
                with self.subTest(who=who, change=changed):
                    lines = crew_trace()
                    row = lines[who][2]
                    if changed:
                        key = changed.split("=")[0]
                        row = " ".join(changed if v.startswith(key + "=") else v for v in row.split())
                    lines[who][2] = row if changed else ""
                    with self.assertRaises(RuntimeError):
                        verify(lines, crew=True)

    def test_each_connection_has_a_unique_identity(self):
        for player in (-1, 12, 13, 14, 16):
            lines = crew_trace()
            lines["bank"] = [s.replace("self=15", f"self={player}") for s in lines["bank"]]
            with self.subTest(player=player), self.assertRaises(RuntimeError):
                verify(lines, crew=True)

    def test_extra_clients_report_network_settings_and_faults(self):
        lines = crew_trace()
        for rows in lines.values():
            rows[:0] = ["PktLag set to 65", "PktLoss set to 2"]
        verify(lines, impaired=True, crew=True)
        lines["gate"].pop(0)
        with self.assertRaises(RuntimeError):
            verify(lines, impaired=True, crew=True)
        lines = crew_trace()
        lines["bank"].append("LogNet: Error: lost connection")
        with self.assertRaises(RuntimeError):
            verify(lines, crew=True)
