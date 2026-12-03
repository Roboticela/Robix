"""Verify release layout, relocation, compatibility metadata and output naming."""
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
WINDOWS = os.name == "nt"
EXT = ".exe" if WINDOWS else ""
HOST = "WindowsX64" if WINDOWS else "LinuxX64"


def verify(build, work):
    work.mkdir()

    def invoke(*args, status=0, **kwargs):
        result = subprocess.run(args, capture_output=True, text=True, timeout=90, **kwargs)
        assert result.returncode == status, (args, result.stdout, result.stderr, result.returncode)
        return result

    def command(*args, status=0):
        return invoke(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, *args, status=status)

    staged = work / "Robix Staged"
    repeated = work / "Robix Repeated"
    release = json.loads(command("distribute", staged).stdout)
    assert release == json.loads(command("distribute", repeated).stdout)
    assert release["Target"] == HOST and release["LanguageEdition"] == release["RuntimeAbi"] == "1"
    assert (staged / "Shared/Distribution.json").read_bytes() == (repeated / "Shared/Distribution.json").read_bytes()
    assert "already exists" in command("distribute", staged, status=1).stderr
    installed = staged.rename(work / "Relocated Toolchain")
    assert set(path.name for path in installed.iterdir()) == {"Bin", "Packages", "Shared", "Library", "Documentation"}
    assert not list((installed / "Documentation").iterdir())
    assert not list((installed / "Packages/Installed").iterdir())
    assert set(path.name for path in (installed / "Bin").iterdir()) == {"Robix" + EXT, "Robixc" + EXT}
    assert (installed / "Packages/Builtin/Robix/Packages.md").is_file()

    tools = installed / "Bin"
    cli = installed / "Shared/Toolchain/Build.py"
    source = work / "Program.rx"
    source.write_text("Import Robix.Core; Function Main(): Int32 { Return 42; }", encoding="ascii")
    invoke(tools / ("Robix" + EXT), source, status=42)
    invoke(tools / ("Robixc" + EXT), source)
    program = work / "Build" / (f"Program-{HOST}" + EXT)
    invoke(program, status=42)
    assert "outside the Robix installation" in invoke(tools / ("Robixc" + EXT), source, installed / "Library" / ("Out" + EXT), status=1).stderr
    invoke(sys.executable, cli, "compile", source, work / ("Managed" + EXT))
    invoke(work / ("Managed" + EXT), status=42)
    capabilities = json.loads(invoke(sys.executable, cli, "capabilities").stdout)
    assert capabilities["FileRoles"][".rxu"] == "Reserved"
    assert all(target["status"] == "Planned" for target in capabilities["Targets"] if target["architecture"] == "ARM64")

    package = work / "Author"
    package.mkdir()
    manifest = package / "Tools.rxp"
    manifest.write_text('Package Tools { Entry = "Tools.rx"; Version = "1.0.0"; }', encoding="ascii")
    (package / "Tools.rx").write_text('Package Acme.Tools Version "1.0.0" Edition "1";\n'
                                     'Function Value(): Int32 { Return 42; }\n', encoding="ascii")
    repository = work / "Repository"
    invoke(sys.executable, cli, "publish", manifest, "--Versioned", "--Repository", repository)
    project = work / "App.rxp"
    project.write_text('Project App { Entry = "Program.rx"; Repository Local { Location = "Repository"; } '
                       'Dependency "Acme.Tools" { Requested = "1.0.0"; Source = "Local"; } }', encoding="ascii")
    source.write_text("Import Acme.Tools; Function Main(): Int32 { Return Acme.Tools.Value(); }", encoding="ascii")
    invoke(sys.executable, cli, "restore", project)
    record = installed / "Packages/Installed/Acme.Tools/1.0.0/Package.rx"
    assert record.is_file()
    invoke(sys.executable, cli, "build", project)
    invoke(work / "Build" / (f"App-{HOST}" + EXT), status=42)
    assert release == json.loads(invoke(sys.executable, cli, "check-distribution", installed).stdout)

    toolchain = work / "Native.rxp"
    toolchain.write_text('Toolchain Native { RuntimeAbi = "2"; }', encoding="ascii")
    project.write_text('Project App { Entry = "Program.rx"; ToolchainFile = "Native.rxp"; }', encoding="ascii")
    assert "requires RuntimeAbi 2" in invoke(sys.executable, cli, "build", project, status=1).stderr

    tampered = repeated / "Shared" / HOST / "Host.ll"
    tampered.write_bytes(tampered.read_bytes() + b"\n; outdated support file\n")
    assert "integrity mismatch" in command("check-distribution", repeated, status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 24 distribution layout, relocation, artifact names and compatibility passed")
