"""Exercise maintenance on a verified native release."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / folder) for folder in ("Bootstrap", "Distribution")]
import Distribution
from Install import STORE, install, root_path
import Layout
import Release


def verify(release, work):
    root = work / "Robix installation"
    sibling = work / "Project.rx"
    sibling.write_text("project outside the installation", encoding="utf-8")
    with patch.dict(os.environ, {"LOCALAPPDATA": str(work / "User"), "ProgramFiles": str(work / "System"),
                                 "XDG_DATA_HOME": str(work / "User")}):
        assert root_path() == work / "User/Robix"
        assert root_path(system=True) == (work / "System/Robix" if os.name == "nt" else Path("/opt/Robix"))

    def command(operation, *args, status=0, message=None):
        result = subprocess.run([sys.executable, "-B", str(ROOT / "Bootstrap/Build.py"),
                                 operation, *map(str, args), "--Root", str(root)],
                                text=True, capture_output=True)
        assert result.returncode == status, result.stdout + result.stderr
        if message:
            assert message in result.stderr, result.stderr
        return result.stdout.strip()

    command("install-toolchain", release)
    command("install-toolchain", release, status=1, message="already installed")
    assert command("toolchain-path") == str(root / "Bin")
    original = Distribution.verify(root)
    for name in Layout.BINARIES:
        binary = root / "Bin" / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([binary, "--Version"], cwd=work, check=True, capture_output=True)
    package = root / STORE / "User.Example/1.0.0/Example.rx"
    package.parent.mkdir(parents=True)
    package.write_text("preserved", encoding="utf-8")
    manifest = root / Layout.MANIFEST
    old = {**original, "ToolchainRelease": "0.9.0"}
    descriptor = root / "Shared/Toolchain/Release.rxp"
    descriptor.write_bytes(Release.descriptor(old).encode("utf-8"))
    startup = root / Layout.STARTUP
    startup.write_bytes(startup.read_bytes().replace(
        f"ToolchainRelease={original['ToolchainRelease']}\n".encode(), b"ToolchainRelease=0.9.0\n"))
    old["Sha256"] = Distribution.immutable_files(root)
    manifest.write_text(json.dumps(old), encoding="utf-8")
    command("install-toolchain", release, "--Update")
    assert Distribution.verify(root) == original
    rename = Path.rename

    def interrupt_publish(path, destination):
        if path.name == "Incoming" and destination == root:
            raise OSError("simulated publish failure")
        return rename(path, destination)

    with patch.object(Path, "rename", interrupt_publish):
        try:
            install(release, root, update=True)
        except OSError as error:
            assert str(error) == "simulated publish failure"
        else:
            raise AssertionError("an interrupted publish must fail")
    assert Distribution.verify(root) == original and package.read_text() == "preserved"
    incompatible = {**original, "BuiltinPackages": {**original["BuiltinPackages"], "Robix.Core": "99.0.0"}}
    manifest.write_text(json.dumps(incompatible), encoding="utf-8")
    command("install-toolchain", release, "--Update", status=1, message="incompatible built-in package version")
    command("install-toolchain", release, "--Repair", status=1, message="incompatible built-in package version")
    manifest.write_text(json.dumps(original), encoding="utf-8")
    binary.unlink()
    command("install-toolchain", release, "--Update", status=1, message="incomplete or damaged")
    command("install-toolchain", release, "--Repair")
    assert binary.is_file()
    unrelated = root / "Unexpected"
    unrelated.mkdir()
    command("uninstall-toolchain", status=1, message="unrelated entry")
    unrelated.rmdir()
    command("uninstall-toolchain")
    assert package.read_text() == "preserved" and not (root / "Bin").exists()
    command("install-toolchain", release)
    assert package.read_text() == "preserved"
    command("uninstall-toolchain", "--RemovePackages")
    assert not root.exists() and sibling.read_text() == "project outside the installation"


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        verify(Path(sys.argv[1]).resolve(), Path(folder))
