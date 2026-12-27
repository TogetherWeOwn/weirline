from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import build_info
import dev


class BuildEvidence(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        base = Path(work.name)
        self.root, self.ue = base / "Game", base / "EngineSource"
        self.args = self.root, self.ue, dev.REVISION
        self.module = self.root / "Binaries/Win64/UnrealEditor-Weirline.dll"
        self.rules = self.root / "Source/Game/Rules.cpp"
        self.worker = self.ue / "Engine/Binaries/Win64/ShaderCompileWorker.exe"
        for path in (self.root / "Weirline.uproject", self.root / "Config/DefaultEngine.ini",
                     self.module, self.rules, self.worker, self.worker.with_name("UnrealEditor.exe"),
                     self.worker.with_name("UnrealEditor-Cmd.exe")):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"fixture")
        self.initial = build_info.sources(self.root)

    def test_require_the_worker_for_editor_proofs(self):
        self.assertEqual(dev.targets("editor"), ["ShaderCompileWorker", "WeirlineEditor"])
        self.assertEqual(dev.targets("server"), ["WeirlineServer"])
        self.worker.unlink()
        with self.assertRaisesRegex(RuntimeError, "ShaderCompileWorker"):
            build_info.record(*self.args, self.initial)

    def test_no_proof_for_unrecorded_or_changed_products(self):
        with self.assertRaises(RuntimeError):
            build_info.verified(*self.args)
        build_info.record(*self.args, self.initial)
        current = build_info.verified(*self.args)
        self.assertEqual(current["inputs"], self.initial)
        for file in (self.rules, self.module, self.root / "Config/DefaultEngine.ini", self.worker):
            with self.subTest(path=file.name):
                file.write_bytes(b"changed")
                with self.assertRaises(RuntimeError):
                    build_info.verified(*self.args)
                file.write_bytes(b"fixture")
        self.assertEqual(build_info.verified(*self.args), current)

    def test_interrupted_rebuild_does_not_replace_proof(self):
        build_info.record(*self.args, self.initial)
        old = build_info.verified(*self.args)
        added = self.rules.with_name("Feature.h")
        added.write_bytes(b"changed")
        with self.assertRaises(RuntimeError):
            build_info.record(*self.args, self.initial)
        added.unlink()
        self.assertEqual(build_info.verified(*self.args), old)

    @unittest.skipUnless(sys.platform == "win32", "Windows file permissions")
    def test_receipt_inherits_access_from_proof_folder(self):
        proof = self.root / "Saved/Proof"
        proof.mkdir(parents=True)
        # Give only the fixture's creator an inheritable read rule so the
        # destination has a different ACL from a private temporary directory.
        subprocess.run(["icacls", proof, "/grant", "*S-1-3-0:(OI)(CI)(IO)(R)"],
                       check=True, stdout=subprocess.DEVNULL)
        peer = proof / "peer.txt"
        peer.touch()

        def permissions(path):
            output = self.root / "permissions.txt"
            subprocess.run(["icacls", path, "/save", output], check=True, stdout=subprocess.DEVNULL)
            return output.read_text(encoding="utf-16-le").splitlines()[1]

        expected = permissions(peer)
        for content in (b"original", b"rebuilt"):
            self.module.write_bytes(content)
            build_info.record(*self.args, self.initial)
            self.assertEqual(permissions(proof / "build.json"), expected)
            build_info.verified(*self.args)
