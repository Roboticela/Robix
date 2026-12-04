"""Integration coverage for phase 1 section 04. Run after Build.py build."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DRIVER = ROOT / "Bootstrap/Build.py"
EXT = ".exe" if os.name == "nt" else ""


def command(*args, status=0, build=None):
    options = ["--BuildDir", build] if build is not None else []
    result = subprocess.run([sys.executable, "-B", DRIVER, *options, *args], capture_output=True, text=True)
    assert result.returncode == status, (args, result.returncode, result.stderr)
    return result


def exercise(root, build=None):
    def cmd(*args, status=0):
        return command(*args, status=status, build=build)

    project = root / "App.rxp"
    workspace = root / "Suite.rxp"
    package_dir = root / "Packages/Helpers"
    package_dir.mkdir(parents=True)
    package = package_dir / "Helpers.rxp"
    program = root / "App.rx"
    test = root / "Smoke.test.rx"
    program.write_text("Function Main(): Int32 { Return 42; }")
    test.write_text("Function Main(): Int32 { Return 0; }")
    (package_dir / "Helpers.rx").write_text("Function Answer(): Int32 { Return 42; }")
    package.write_text('Package Helpers { Version = "1.0"; Entry = "Helpers.rx"; }')
    workspace.write_text('Workspace Suite { Member = "App.rxp"; Member = "Packages/Helpers/Helpers.rxp"; }')
    checksum = "sha256:" + "ab" * 32
    manifest = f"""Project App {{
        Entry = "App.rx";
        Test = "Smoke.test.rx";
        SyntaxExtension = "Syntax.rx";
        CompilerExtension = "Plugin.rx";
        Dependency Helpers {{
            Requested = "^1"; Resolved = "1.0"; Integrity = "{checksum}";
            Target "x86_64-pc-windows-msvc" {{ Resolved = "1.1"; Integrity = "{checksum}"; }}
        }}
    }}"""
    project.write_text(manifest)
    for section in ("Compilation", "Diagnostics"):
        project.write_text(f"Project App {{ {section} {{}} }}", encoding="ascii")
        assert "reserved in .rxp for Phase 49" in cmd("check", project, status=1).stderr
    project.write_text(manifest)
    sidecar = root / "Robix.Parser.toml"
    sidecar.write_text("", encoding="ascii")
    assert "settings belong in .rxp" in cmd("check", project, status=1).stderr
    sidecar.unlink()
    for name in ["Syntax.rx", "Plugin.rx"]:
        (root / name).write_text("")
    supplemental = root / "Values.rx"
    supplemental.write_text("Function Value(): Int32 => 42;", encoding="ascii")
    program.write_text("Function Main(): Int32 { Return Value(); }", encoding="ascii")
    project.write_text('Project App { Entry = "App.rx"; Source = "Values.rx"; }')
    cmd("interpret", project, status=42)
    project.write_text(manifest.replace('Entry = "App.rx";', 'Entry = "App.rx"; Source = "Smoke.test.rx";'))
    cmd("check", project, status=1)
    program.write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    project.write_text(manifest)
    cmd("check", workspace)
    config = json.loads(cmd("check", project, "--Report").stdout)
    record = config["Dependency"]["Helpers"]
    assert (record["Requested"], record["Resolved"], record["Integrity"]) == ("^1", "1.0", checksum)
    assert record["Target"]["x86_64-pc-windows-msvc"]["Resolved"] == "1.1"
    assert json.loads((root / "Build/Reports/App.json").read_text()) == config
    versioned = manifest.replace("Project App {", 'Project App { FormatVersion = "1"; Version = "2.0.1";')
    project.write_text(versioned)
    config = json.loads(cmd("check", project, "--Report").stdout)
    assert config["FormatVersion"] == "1" and config["Version"] == "2.0.1"
    for invalid in (versioned.replace('FormatVersion = "1"', 'FormatVersion = "2"'),
                    versioned.replace('"2.0.1"', '"2.01.0"')):
        project.write_text(invalid)
        cmd("check", project, status=1)
    project.write_text(manifest)
    (root / "Build/Cache").mkdir()
    (root / "Build/Cache/unused.cache").write_bytes(b"disposable")
    shutil.rmtree(root / "Build")
    cmd("compile", project)
    target = "WindowsX64" if os.name == "nt" else "LinuxX64"
    assert subprocess.run([root / "Build" / "App" / target / ("App" + EXT)]).returncode == 42
    cmd("interpret", project, status=42)
    cmd("test", workspace)
    test.write_text("Function Main(): Int32 { Return 5; }")
    cmd("test", workspace, status=5)
    assert "Skipped" in cmd("test", program).stdout
    for suffix in [".rxu", ".rx3d", ".rxcode", ".json", ".ll"]:
        bad = root / ("Unexpected" + suffix)
        bad.write_bytes(program.read_bytes())
        for action in ["compile", "interpret"]:
            err = cmd(action, bad, status=1).stderr
            assert ("reserved" if suffix in {".rxu", ".rx3d"} else "source must use") in err
        assert cmd("check", bad, status=1).returncode == 1
    for prop, invalid in [("Entry", "Smoke.test.rx"), ("Test", "App.rx"),
                          ("SyntaxExtension", "Syntax.rxs"), ("CompilerExtension", "Plugin.rx3d")]:
        project.write_text(f'Project App {{ {prop} = "{invalid}"; }}')
        cmd("check", project, status=1)
    for invalid in [manifest.replace(checksum, "bad"), manifest.replace("Requested", "LockFile"),
                    'Project App { DependencyFile = "deps.json"; }']:
        project.write_text(invalid)
        cmd("check", project, status=1)
    project.write_text(manifest)
    for name in ["Robix.lock", "App.rxlock", "Packages.lock", "Dependencies.json", "Dependencies.toml"]:
        sidecar = root / name
        sidecar.write_text("{}")
        cmd("check", project, status=1)
        cmd("interpret", program, status=1)
        sidecar.unlink()
    cmd("compile", program, project, status=1)
    assert project.read_text() == manifest
    cmd("compile", program, program, status=1)
    assert program.read_text().endswith("Return 42; }")
    workspace.write_text('Workspace Suite { Member = "Suite.rxp"; }')
    assert "cyclic" in cmd("check", workspace, status=1).stderr
    workspace.write_text('Workspace Suite { Member = "App.rx"; }')
    assert "require .rxp" in cmd("check", workspace, status=1).stderr

    for output, kind in [("Helpers.o", "object"), ("Helpers.s", "assembly"), ("Helpers.a", "static")]:
        dest = root / output
        cmd("compile", package, dest, "--Emit", kind, "--Edition1Seed")
        assert dest.stat().st_size > 0
    assert b"module.o" in subprocess.check_output(["llvm-ar", "t", root / "Helpers.a"])
    library = root / ("Helpers.dll" if os.name == "nt" else "Helpers.so")
    cmd("compile", package, library, "--Emit", "shared")
    # Load in a child so Windows releases the mapped DLL before cleanup.
    subprocess.run([sys.executable, "-c",
                    "import ctypes,sys; assert getattr(ctypes.CDLL(sys.argv[1]), 'Robix.Answer')() == 42", library], check=True)
    assert project.read_text() == manifest


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        exercise(Path(temp), Path(sys.argv[1]) if len(sys.argv) > 1 else None)
    print("Project formats, test selection, native artifacts and output separation passed")
