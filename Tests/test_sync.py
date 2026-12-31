from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import dev


class EngineSync(unittest.TestCase):
    def test_windows_sync_keeps_turnkey_icons_and_skips_platform_libraries(self):
        with tempfile.TemporaryDirectory() as work:
            ue = Path(work)
            manifest = ue / "Engine/Build/Commit.gitdeps.xml"
            manifest.parent.mkdir(parents=True)
            icons = "Engine/Source/Programs/AutomationTool/IOS/Resources"
            manifest.write_text(f"""<DependencyManifest><Files>
                <File Name="{icons}/GreenCheck.png" />
                <File Name="{icons}/GreyCheck.png" />
                <File Name="{icons}/SourceArt/GreyCheck.psd" />
                <File Name="Engine/ThirdParty/IOS/Release/codec.a" />
                <File Name="Engine/ThirdParty/IOS/Debug/codec.a" />
                <File Name="Engine/Plugin/lib/iOS/archive.a" />
                <File Name="Engine/Plugin/lib/IOSExtra/setup.ini" />
            </Files></DependencyManifest>""", encoding="utf-8")
            with (
                patch.object(sys, "platform", "win32"),
                patch.object(dev, "engine_root", return_value=ue),
                patch.object(sys, "argv", ["dev.py", "sync"]),
                patch.object(dev.sp, "run") as run,
            ):
                dev.main()
            run.assert_called_once()
            flags = [arg.removeprefix("--exclude=") for arg in run.call_args.args[0]
                     if arg.startswith("--exclude=")]
            self.assertCountEqual(flags, [
                "Linux", "LinuxArm64", "Mac", "Android", "TVOS",
                "/Engine/ThirdParty/IOS", "/Engine/Plugin/lib/iOS", f"/{icons}/SourceArt",
            ])
