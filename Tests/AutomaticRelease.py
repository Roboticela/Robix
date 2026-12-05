"""Verify version allocation and publishing without writing to GitHub."""
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
RELEASE = ROOT / ".github/scripts/release.py"
sys.path.insert(0, str(RELEASE.parent))
from release_notes import functions, package_changes, render


class AutomaticRelease(unittest.TestCase):
    def setUp(self):
        self.release = runpy.run_path(str(RELEASE))
        self.next_version = self.release["next_version"]
        self.publish = self.release["publish"]

    def archive_matrix(self, root, version):
        distribution = root / "Robix"
        manifest = distribution / "Shared/Distribution.json"
        manifest.parent.mkdir(parents=True)
        binary = distribution / "Bin/Robix"
        binary.parent.mkdir()
        binary.write_bytes(b"verified package")
        binary.chmod(0o755)
        assets = root / "Assets"
        targets = {"WindowsX64": ".zip", "WindowsARM64": ".zip", "LinuxX64": ".tar.gz", "LinuxARM64": ".tar.gz"}
        for target, suffix in targets.items():
            manifest.write_text(json.dumps({"Target": target, "ToolchainRelease": version}), encoding="utf-8")
            self.release["archive_distribution"](version, target, assets, distribution)
            archive = assets / f"Robix-{version}-{target}{suffix}"
            self.assertTrue(archive.is_file())
            if suffix == ".tar.gz" and os.name != "nt":
                with tarfile.open(archive) as package:
                    self.assertTrue(package.getmember("Robix/Bin/Robix").mode & 0o111)
        return assets

    def test_next_published_version(self):
        self.assertEqual(self.next_version([]), "0.0.0.0")
        self.assertEqual(self.next_version([
            {"draft": True, "tag_name": "v0.0.0.12"},
            {"draft": False, "tag_name": "v1.0.0"},
            {"draft": False, "tag_name": "v0.0.0.9"},
            {"draft": False, "tag_name": "0.0.0.10"},
        ]), "0.0.0.11")

    def test_failure_and_retry_preserve_releases(self):
        marker = "<!-- robix-release-run:100 -->"
        environment = {"GITHUB_RUN_ID": "100", "GITHUB_RUN_ATTEMPT": "1", "GITHUB_SHA": "a" * 40}
        history = [{"id": 1, "draft": False, "tag_name": "v0.0.0.0", "body": "Earlier release"}]
        earlier = history[0].copy()
        calls = []

        def api(*args, data=None):
            calls.append(args)
            if "POST" in args:
                draft = {"id": len(history) + 1, **data}
                history.append(draft)
                return draft.copy()
            if "PATCH" in args:
                current = next(row for row in history if args[3].endswith(f"/{row['id']}"))
                self.assertTrue(current["draft"])
                current.update(data)
                return current
            return []

        with tempfile.TemporaryDirectory() as folder, patch.dict("os.environ", environment):
            assets = self.archive_matrix(Path(folder), "0.0.0.1")
            with patch.dict(self.publish.__globals__, {"releases": lambda _: history, "gh_json": api,
                                                       "render": lambda *args: "### Added\n\n- New API"}):
                arm64 = assets / "Robix-0.0.0.1-LinuxARM64.tar.gz"
                contents = arm64.read_bytes()
                arm64.unlink()
                with self.assertRaisesRegex(RuntimeError, "LinuxARM64"):
                    self.publish("example/Robix", "0.0.0.1", assets, marker)
                arm64.write_bytes(b"corrupted")
                with self.assertRaisesRegex(RuntimeError, "checksum.*LinuxARM64"):
                    self.publish("example/Robix", "0.0.0.1", assets, marker)
                self.assertFalse(calls)
                arm64.write_bytes(contents)

                with patch("subprocess.run", side_effect=subprocess.CalledProcessError(1, "gh release upload")):
                    with self.assertRaises(subprocess.CalledProcessError):
                        self.publish("example/Robix", "0.0.0.1", assets, marker)
                self.assertEqual(self.next_version(history), "0.0.0.1")
                self.assertTrue(history[1]["draft"])
                self.assertFalse(any("PATCH" in call for call in calls))

                with patch.dict("os.environ", {"GITHUB_RUN_ATTEMPT": "2"}), patch("subprocess.run") as upload:
                    self.publish("example/Robix", "0.0.0.1", assets, marker)
                    self.publish("example/Robix", "0.0.0.1", assets, marker)
                    upload.assert_called_once()
                    self.assertEqual(set(upload.call_args.args[0][4:-2]), {str(path) for path in assets.iterdir()})
                self.assertEqual(self.next_version(history), "0.0.0.2")
                self.assertEqual(history[0], earlier)
                self.assertTrue(history[1]["draft"])
                self.assertEqual(history[2]["tag_name"], "v0.0.0.1")
                self.assertIn("- New API", history[2]["body"])
                self.assertFalse(any("DELETE" in call for call in calls))

    def test_package_notes_include_qualified_api_changes(self):
        old = """Namespace Values {
    Function Old(value: Int32): Bool { Return True; }
    Private Function Hidden(): Void;
    // Function Comment(): Void;
}"""
        new = """Namespace Values {
    Static Function New(
        value: Int32, scale: Int32
    ): Int32 { Return value * scale; }
    Private Function Hidden(): Void;
}"""
        info = {"Domain": "Foundational values"}
        before = {"Robix.Core": (info, {"Core.rx": old}, functions(old))}
        after = {"Robix.Core": (info, {"Core.rx": new}, functions(new))}
        added, changed, removed = package_changes(before, after)
        self.assertEqual(added, ["Added functions to `Robix.Core`.\n  - `Values.New(value: Int32, scale: Int32): Int32`"])
        self.assertEqual(changed, [])
        self.assertEqual(removed, ["Removed functions from `Robix.Core`.\n  - `Values.Old(value: Int32): Bool`"])
        initial, _, _ = package_changes({}, after)
        self.assertIn("Added the `Robix.Core` package", initial[0])

    def test_notes_compare_to_published_tag(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            environment = {key: value for key, value in os.environ.items()
                           if not key.startswith(("GIT_CONFIG_", "GIT_DIR", "GIT_WORK_TREE"))}

            def git(*args):
                return subprocess.check_output(
                    ["git", "-C", root, "-c", "user.name=Robix Test",
                     "-c", "user.email=robix-test@example.com", *args], encoding="utf-8", env=environment)

            git("init", "--quiet")
            package = root / "Packages/Builtin/Robix.Core"
            package.mkdir(parents=True)
            (package.parent / "Catalog.json").write_text(json.dumps([
                {"Name": "Robix.Core", "Domain": "Foundational values", "Status": "Available"},
            ]), encoding="utf-8")
            source = package / "Core.rx"
            header = 'Package Robix.Core Version "1.0.0" Edition "1";\n'
            source.write_text(header + "Function Old(): Int32 => 1;", encoding="utf-8")
            git("add", ".")
            git("commit", "--quiet", "-m", "Add initial package")
            git("tag", "v0.0.0.0")
            source.write_text(header + "Function New(): Int32 => 2;", encoding="utf-8")
            git("add", ".")
            git("commit", "--quiet", "-m", "Update the value API")
            with patch("release_notes.git", git):
                notes = render("example/Robix", "HEAD", "v0.0.0.0")
            self.assertIn("### Added\n\n- Added functions to `Robix.Core`.\n  - `New(): Int32`", notes)
            self.assertIn("### Removed\n\n- Removed functions from `Robix.Core`.\n  - `Old(): Int32`", notes)
            self.assertIn("### Changed\n\n- Update the value API", notes)
            self.assertIn("/compare/v0.0.0.0...HEAD", notes)


if __name__ == "__main__":
    unittest.main()
