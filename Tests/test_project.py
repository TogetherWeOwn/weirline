from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]


def ignored(name):
    result = subprocess.run(
        ["git", "check-ignore", "--no-index", "--quiet", "--", name], cwd=ROOT, check=False
    )
    if result.returncode not in (0, 1):
        raise RuntimeError(f"Unable to check {name}")
    return result.returncode == 0


class PublicWorkspace(unittest.TestCase):
    def test_artifacts_stay_out_of_normal_git_add(self):
        for name in (
            "Saved/Logs/build.log", "Source/Weirline/Saved/Copy.cpp",
            "Local/Intake/Intake.wlp", "Local/Intake/Intake.json",
            "Content/Depot.uasset", "Content/Yard.umap", "Content/Private/record.wav",
            "SourceArt/model.blend", "Local/guide.md", "Local/Tools/setup.py",
            "Config/Local.ini", ".env", "Tools/cloud.env", "Secrets/manifest.json",
            "DerivedDataCache/objects", "Source/Weirline/Intermediate/Types.generated.h",
            "Docs/art.png", "Engine/Binaries/Win64/UnrealEditor.exe",
            ".agents/skills/verify-weirline/private.md", ".agents/skills/other/SKILL.md",
            ".agents/skills/verify-weirline/features/capture.png",
        ):
            with self.subTest(name=name):
                self.assertTrue(ignored(name))

    def test_sources_survive_a_clean_checkout(self):
        for name in (
            "AGENTS.md", "Config/DefaultInput.ini", "Content/.gitkeep",
            "Source/Weirline/Rules/Run.h", "Source/Weirline/Rules/Run.cpp",
            "Source/Weirline.Build.cs", "Tools/check.py", "Tests/RunTests.cpp",
            "Weirline.uproject", "Weirline.vsconfig",
            ".agents/skills/verify-weirline/SKILL.md", ".agents/skills/verify-weirline/features/carry.md",
        ):
            with self.subTest(name=name):
                self.assertFalse(ignored(name))
