from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from walk import verify, verify_mix


class SoundCheck(unittest.TestCase):
    def test_mix_requires_confirmed_events_and_active_buffers(self):
        for events in (60, 62):
            line = f"LogTemp: Display: WL mix events={events} powered=8192 muted=1"
            self.assertEqual(verify_mix([line])["event_mask"], events)
        for events in (0, 4, 56, 52, 44, 28, 124):
            with self.assertRaises(RuntimeError):
                verify_mix([f"WL mix events={events} powered=8192 muted=1"])
        for bad in ([], [line, line], [line[:-1] + "0"], [line.replace("8192", "2048")]):
            with self.assertRaises(RuntimeError):
                verify_mix(bad)


def trip(sprint=375):
    return [
        "WL state rev=0 phase=0 player=-1 x=-950 y=0 event=start",
        "WL view self=12 rev=0 phase=0 player=-1 x=-950 y=0",
        "WL key name=E state=down",
        "WL order player=12 action=0 seen=0 x=-1042 y=92 result=0",
        "WL state rev=1 phase=1 player=12 x=0 y=0 event=order",
        "WL reply result=0",
        "WL view self=12 rev=1 phase=1 player=12 x=0 y=0",
        "WL key name=E state=up",
        "WL key name=LeftShift state=down",
        "WL key name=W state=down",
        "WL key name=W state=up",
        "WL key name=LeftShift state=up",
        f"WL sprint speed={sprint}",
        "WL key name=E state=down",
        "WL order player=12 action=2 seen=1 x=-392 y=92 result=2",
        "WL reply result=2",
        "WL key name=E state=up",
        "WL key name=Q state=down",
        "WL order player=12 action=1 seen=1 x=-392 y=92 result=0",
        "WL state rev=2 phase=0 player=-1 x=-392 y=92 event=order",
        "WL reply result=0",
        "WL view self=12 rev=2 phase=0 player=-1 x=-392 y=92",
        "WL key name=Q state=up",
        "WL key name=E state=down",
        "WL order player=12 action=0 seen=2 x=-392 y=92 result=0",
        "WL state rev=3 phase=1 player=12 x=0 y=0 event=order",
        "WL reply result=0",
        "WL view self=12 rev=3 phase=1 player=12 x=0 y=0",
        "WL key name=E state=up",
        "WL key name=W state=down",
        "WL key name=W state=up",
        "WL walk speed=300",
        "WL key name=E state=down",
        "WL order player=12 action=2 seen=3 x=872 y=92 result=0",
        "WL state rev=4 phase=2 player=12 x=950 y=0 event=order",
        "WL reply result=0",
        "WL view self=12 rev=4 phase=2 player=12 x=950 y=0",
        "WL key name=E state=up",
        "WL walk complete",
    ]


class SoloProof(unittest.TestCase):
    def test_control_only_changes_sprint(self):
        normal = trip()
        control = trip(540)
        self.assertEqual(verify(normal, False)["walk_cm_s"], verify(control, True)["walk_cm_s"])
        with self.assertRaises(RuntimeError):
            verify(control, False)
        with self.assertRaises(RuntimeError):
            verify(normal, True)

    def test_actions_without_keys_do_not_prove_controls(self):
        rows = [line for line in trip() if "WL key" not in line]
        with self.assertRaisesRegex(RuntimeError, "Unexpected controls"):
            verify(rows, False)
        rows = trip()
        press = rows.index("WL key name=Q state=down")
        rows[press], rows[press + 1] = rows[press + 1], rows[press]
        with self.assertRaisesRegex(RuntimeError, "Unexpected controls"):
            verify(rows, False)

    def test_reject_silent_failures(self):
        for match, before, after in (
            ("action=2 seen=1", "result=2", "result=0"),
            ("action=1 seen=1", "player=12", "player=14"),
            ("view self=12 rev=2", "x=-392", "x=-950"),
            ("walk speed=", "300", "260"),
            ("view self=12 rev=4", "rev=4", "rev=3"),
            ("walk complete", "complete", "aborted"),
            ("reply result=2", "result=2", "result=0"),
            ("key name=Q state=up", "up", "down"),
        ):
            with self.subTest(match=match):
                rows = [row.replace(before, after) if match in row else row for row in trip()]
                self.assertNotEqual(rows, trip())
                with self.assertRaises(RuntimeError):
                    verify(rows, False)
        with self.assertRaises(RuntimeError):
            verify(trip() + ["Assertion failed: controller"], False)

    def test_input_error_invalidates_a_finished_walk(self):
        with self.assertRaises(RuntimeError):
            verify(trip() + ["LogEnhancedInput: Error: Null player input"], False)

    def test_player_must_begin_on_the_loading_pad(self):
        lines = [row.replace("seen=0 x=-1042 y=92", "seen=0 x=55 y=79") for row in trip()]
        with self.assertRaisesRegex(RuntimeError, "loading pad"):
            verify(lines, False)


class SoundFile(unittest.TestCase):
    def test_save_the_generated_stereo_frames_without_resampling(self):
        import struct
        import tempfile
        import wave
        import walk
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            path = folder / "yard.pcm"
            rate = 16000
            frames = 4 * rate
            record = f"LogTemp: Display: WL take frames={frames} rate={rate}"
            good = struct.pack("<hhhh", 1015, -1317, -990, 1172) * (frames // 2)
            for raw in (bytes(len(good)), good[:-1], good + bytes(4),
                        struct.pack("<hh", 317, 317) * frames, struct.pack("<hh", 400, 0) * frames,
                        struct.pack("<hh", 230, -32768) * frames):
                path.write_bytes(raw)
                with self.assertRaises(RuntimeError):
                    walk.save_take(folder, [record])
            path.write_bytes(good)
            for logs in ([], [record, record], [record + "?"], [record.replace("16000", "0")]):
                with self.assertRaises(RuntimeError):
                    walk.save_take(folder, logs)
            result = walk.save_take(folder, [record])
            with wave.open(str(folder / result["file"]), "rb") as audio:
                self.assertEqual((audio.getframerate(), audio.getnchannels(), audio.getsampwidth()), (rate, 2, 2))
                self.assertEqual(audio.readframes(frames), good)
            self.assertEqual(result["frames"], frames)


class ViewSweep(unittest.TestCase):
    def test_require_the_actual_camera_and_pawn_in_both_stances(self):
        import walk
        rows = [f"WL look index={n} loaded={n // 8} heading={(135 + 45*n) % 360} "
                f"north=0 width={2380 if n < 8 else 2500} lead=56 px=415 py=310"
                for n in range(16)] + ["WL strafe heading=90 moving=0 speed=375 px=420 py=291"]
        self.assertEqual(len(walk.verify_survey(rows, (800, 600))), 17)
        for i, old, new in [
            (0, "heading=135", "heading=0"), (1, "index=1", "index=2"),
            (3, "north=0", "north=45"), (4, "lead=56", "lead=0"),
            (5, "width=2380", "width=2500"), (9, "width=2500", "width=2380"),
            (2, "width=2380", "width=3808"), (11, "width=2500", "width=4000"),
            (8, "loaded=1", "loaded=0"), (11, "py=310", "py=620"),
            (-1, "heading=90", "heading=0"), (-1, "moving=0", "moving=90"),
            (-1, "speed=375", "speed=0")
        ]:
            changed = rows.copy()
            changed[i] = rows[i].replace(old, new)
            with self.subTest(field=old), self.assertRaises(RuntimeError):
                walk.verify_survey(changed, (800, 600))
        for bad in (rows[:-1], rows[1:], rows + rows, []):
            with self.assertRaises(RuntimeError):
                walk.verify_survey(bad, (800, 600))


class FrameEvidence(unittest.TestCase):
    def test_require_distinct_complete_frames_including_the_prompt_before_fitting(self):
        import struct
        import tempfile
        import zlib
        from walk import images

        def chunk(name, body):
            return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

        def frame(value):
            return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0))
                    + chunk(b"IDAT", zlib.compress(bytes([0, value, 0, 0]))) + chunk(b"IEND", b""))

        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            names = [f"yard-{n}.png" for n in range(5)]
            for index, name in enumerate(names):
                (folder / name).write_bytes(frame(index))
            self.assertEqual(images(folder, (1, 1)), names)
            for broken in (frame(2), frame(3)[:-1], frame(3)[:24]):
                (folder / names[3]).write_bytes(broken)
                with self.assertRaises(RuntimeError):
                    images(folder, (1, 1))
            (folder / names[3]).unlink()
            with self.assertRaises(FileNotFoundError):
                images(folder, (1, 1))
