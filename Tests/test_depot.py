from hashlib import sha256
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import depot


class Depot(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        base = Path(work.name)
        self.mirror = base / "mirror"
        self.cache = base / "cache"
        (self.mirror / "manifests").mkdir(parents=True)
        (self.mirror / "blobs").mkdir()
        self.body = b"sample object for transfer tests"
        self.digest = sha256(self.body).hexdigest()
        self.blob = self.mirror / "blobs" / self.digest
        self.blob.write_bytes(self.body)
        self.asset = dict(id="test-block", kind="source", format="blend", size=len(self.body),
                          sha256=self.digest, rights="original", approval="decision-0123456789abcdef")

        self.decision = self.mirror / "decisions" / "decision-0123456789abcdef.json"
        self.decision.parent.mkdir()
        self.record = {
            "schema": 1, "project": "Weirline", "channel": "prototype", "status": "approved",
            "approval": self.asset["approval"],
            "files": {"source/test-block.blend": {"size": len(self.body), "sha256": self.digest,
                                                  "rights": "original"}},
        }
        self.decision.write_text(json.dumps(self.record))

    def index(self, assets):
        data = {"schema": 1, "project": "Weirline", "channel": "prototype", "assets": assets}
        raw = (json.dumps(data, separators=(",", ":")) + "\n").encode()
        key = sha256(raw).hexdigest()
        (self.mirror / "manifests" / f"{key}.json").write_bytes(raw)
        return key

    def load(self, pin):
        return depot.materialize(self.cache, pin, mirror=self.mirror)

    def test_bootstrap(self):
        pin = self.index([])
        self.assertEqual(self.load(pin), 0)
        self.assertEqual(depot.verify(self.cache / pin, pin), 0)

    def test_cached_reads_are_checked_and_repeatable(self):
        pin = self.index([self.asset])
        self.assertEqual(self.load(pin), 1)
        path = self.cache / pin / "source" / "test-block.blend"
        self.assertEqual(path.read_bytes(), self.body)
        self.blob.unlink()
        self.assertEqual(self.load(pin), 1)
        path.write_bytes(b"X" * len(self.body))
        with self.assertRaises(ValueError):
            self.load(pin)
        self.assertEqual(path.read_bytes(), b"X" * len(self.body))

    def test_manifest_id_without_a_game_decision_is_insufficient(self):
        pin = self.index([self.asset])
        self.decision.unlink()
        with self.assertRaises(FileNotFoundError):
            self.load(pin)
        self.assertEqual(list(self.cache.iterdir()), [])

    def test_wrong_decision_is_rejected_before_fetching_media(self):
        self.blob.unlink()
        pin = self.index([self.asset])
        for change in (dict(project="Other"), dict(channel="release"), dict(status="proposed"),
                       dict(approval="decision-0000000000000000"), dict(schema=True),
                       dict(files={}), dict(votes=20)):
            with self.subTest(change=change):
                self.decision.write_text(json.dumps(dict(self.record, **change)))
                with self.assertRaises(ValueError):
                    self.load(pin)
                self.assertEqual(list(self.cache.iterdir()), [])

    def test_new_binary_path_or_rights_requires_a_new_decision(self):
        for change in (dict(id="new-name"), dict(kind="import"), dict(format="glb"),
                       dict(size=1), dict(sha256="0" * 64), dict(rights="licensed")):
            with self.subTest(change=change):
                with self.assertRaisesRegex(ValueError, "unapproved file revision"):
                    self.load(self.index([dict(self.asset, **change)]))
                self.assertEqual(list(self.cache.iterdir()), [])

    def test_one_decision_can_cover_a_pair(self):
        data = b"fixture export"
        digest = sha256(data).hexdigest()
        (self.mirror / "blobs" / digest).write_bytes(data)
        export = dict(self.asset, kind="import", format="glb", sha256=digest, size=len(data))
        self.record["files"]["import/test-block.glb"] = {
            "size": len(data), "sha256": digest, "rights": "original",
        }
        self.decision.write_text(json.dumps(self.record))
        pin = self.index([export, self.asset])
        self.assertEqual(self.load(pin), 2)
        cached = self.cache / pin / "decisions" / self.decision.name
        cached.write_text(json.dumps(dict(self.record, status="withdrawn")))
        with self.assertRaises(ValueError):
            self.load(pin)
        cached.unlink()
        with self.assertRaises(ValueError):
            self.load(pin)

    def test_bad_transfer_publishes_nothing(self):
        pin = self.index([self.asset])
        for payload in (self.body[:-1], self.body + b"X", b"!" * len(self.body)):
            self.blob.write_bytes(payload)
            with self.assertRaises(ValueError):
                self.load(pin)
            self.assertEqual(list(self.cache.iterdir()), [])
        self.blob.write_bytes(self.body)
        self.assertEqual(self.load(pin), 1)

    def test_unapproved_or_ambiguous_entries(self):
        for change in (dict(id="../outside"), dict(id="con"), dict(id="a/b"), dict(size=True),
                       dict(kind="review"), dict(approval="pending"), dict(rights="unclear"),
                       dict(format="exe"), dict(extra="x"), dict(sha256="X"*64)):
            with self.subTest(change=change):
                pin = self.index([dict(self.asset, **change)])
                with self.assertRaises(ValueError):
                    self.load(pin)
                self.assertFalse((self.cache / pin).exists())
        with self.assertRaises(ValueError):
            self.load(self.index([self.asset, self.asset]))

    def test_corrupt_manifest(self):
        pin = self.index([])
        (self.mirror / "manifests" / f"{pin}.json").write_bytes(b"{}")
        with self.assertRaises(ValueError):
            self.load(pin)
        self.assertEqual(list(self.cache.iterdir()), [])

    def test_even_a_pinned_manifest_must_match_schema(self):
        for raw in (
            b'{"schema":1,"schema":1,"project":"Weirline","channel":"prototype","assets":[]}',
            b'{"schema":1,"project":"Other","channel":"prototype","assets":[]}',
            b'{"schema":true,"project":"Weirline","channel":"prototype","assets":[]}',
            b'{"schema":1,"project":"Weirline","channel":"pending","assets":[]}',
        ):
            with self.assertRaises(ValueError):
                depot.entries(raw, sha256(raw).hexdigest())
