"""Verify flat built-in packages and the offline official package boundary."""
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Formats import FormatError
import Layout
import Packages
from PackageStore import official_bundle


def verify(build, work):
    work.mkdir()
    source = ROOT / "Packages/Builtin"
    inventory, paths = Packages.builtin_snapshot(source)
    assert {row["ToolchainRelease"] for row in inventory if row["Status"] == "Available"} == {Layout.RELEASE}
    assert Path("Robix.Core/Values.rx") in paths
    assert Path("Robix.Core/Core.test.rx") in paths
    assert len({path.parts[0] for path in paths if len(path.parts) == 2}) == 3

    fixture = work / "Builtin"
    shutil.copytree(source, fixture)
    core = fixture / "Robix.Core"
    extra_test = core / "Values.test.rx"
    extra_test.write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    targets = [core / name for name in ("Robix.Core.WindowsX64.Static.lib", "Robix.Core.LinuxARM64.o")]
    for artifact in targets:
        artifact.touch()
    manifest = core / "Robix.Core.rxp"
    original_manifest = manifest.read_text(encoding="utf-8").rstrip()
    manifest.write_text(original_manifest[:-1] +
                        'NativeArtifact Windows { File = "Robix.Core.WindowsX64.Static.lib"; Role = "Static"; '
                        'TargetName = "WindowsX64"; } '
                        'NativeArtifact Linux { File = "Robix.Core.LinuxARM64.o"; Role = "Object"; '
                        'TargetName = "LinuxARM64"; } }\n', encoding="utf-8")
    _, paths = Packages.builtin_snapshot(fixture)
    assert all(path.relative_to(fixture) in paths for path in (*targets, extra_test))

    original = official_bundle(fixture, "Robix.Core")
    with (core / "Values.rx").open("ab") as stream:
        stream.write(b"\n// integrity test\n")
    assert official_bundle(fixture, "Robix.Core").integrity != original.integrity

    wrong = core / "Robix.Core.lib"
    wrong.touch()
    try:
        Packages.builtin_snapshot(fixture)
    except FormatError as error:
        assert "target-qualified" in str(error)
    else:
        raise AssertionError("accepted a native artifact with no target")

    def run(*command, status=0):
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (result.stdout, result.stderr)
        return result

    application = work / "Main.rx"
    application.write_text(
        "Import Robix.Core; Function Main(): Int32 { Return 41 + Robix.Core.Values.Integers.Sign(42); }",
        encoding="ascii")
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    manifest = work / "App.rxp"
    manifest.write_text('Project App { Entry = "Main.rx"; Dependency "Robix.Core" { Requested = "1.0.0"; } }',
                        encoding="ascii")
    installed = work / "Installed"
    restored = json.loads(run(*cli, "restore", manifest, "--InstalledRoot", installed).stdout)
    assert "Official" in json.dumps(restored) and not installed.exists()
    assert "requires Official" in run(
        *cli, "install", "Robix.Core", "--Manifest", manifest, "--Version", "1.0.0",
        "--Source", "Installed", "--InstalledRoot", installed, status=1).stderr
    assert not installed.exists()
    run(Layout.tool(build, "Robix"), application, status=42)
    run(Layout.tool(build, "Robixc"), application, work / Layout.binary_name("App"))
    run(work / Layout.binary_name("App"), status=42)
    managed = work / Layout.binary_name("Managed")
    run(*cli, "compile", manifest, managed, "--InstalledRoot", installed)
    run(managed, status=42)

    bad = work / "Invalid.rx"
    bad.write_text('Package Robix.Prototype Version "1.0.0" Edition "1"; Import Acme.User;', encoding="ascii")
    assert "may import only other built-in packages" in run(
        Layout.tool(build, "Robixc"), bad, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(value).resolve() for value in sys.argv[1:]))
    print("Flat built-in layout, architecture naming and offline resolution passed")
