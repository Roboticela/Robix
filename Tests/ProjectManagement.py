"""Exercise versioned restoration, manifest edits and incremental project jobs."""
import json
import os
from pathlib import Path
import shutil
from threading import Barrier
import subprocess
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Project import schedule
from PackageStore import NoRedirect, Store

EXT = ".exe" if os.name == "nt" else ""
DRIVER = ROOT / "Bootstrap/Build.py"


def invoke(build_dir, *args, status=0):
    result = subprocess.run([sys.executable, "-B", DRIVER, "--BuildDir", build_dir, *args],
                            capture_output=True, text=True, timeout=90)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def exercise(build_dir, root):
    root.mkdir()
    target = subprocess.check_output(["llvm-config", "--host-target"], text=True).strip()
    llvm = subprocess.check_output(["llvm-config", "--version"], text=True).strip()
    registry = root / "Repository"
    installed = root / "Packages/Installed"
    author = root / "Author"
    author.mkdir()

    def publish(name, version, body, dependency=""):
        name_only = name.rsplit(".", 1)[1]
        workspace = author / name_only / version
        workspace.mkdir(parents=True)
        source = workspace / f"{name_only}.rx"
        manifest = workspace / f"{name_only}.rxp"
        source.write_text(f'Package {name} Version "{version}" Edition "1";\n{body}\n', encoding="ascii")
        location = json.dumps(registry.as_posix())
        manifest.write_text(f'Package {name_only} {{ Entry = "{source.name}"; Version = "{version}"; '
                            f'Repository Local {{ Location = {location}; }} {dependency} }}', encoding="ascii")
        if dependency:
            invoke(build_dir, "restore", manifest, "--InstalledRoot", installed)
        return json.loads(invoke(build_dir, "publish", manifest, "--Versioned", "--Repository", registry,
                                 "--InstalledRoot", installed).stdout)

    def base(version, answer):
        return publish("Acme.Base", version, f"Function Answer(): Int32 {{ Return {answer}; }}")

    initial_base = base("1.0.0", 41)
    dependency = 'Dependency "Acme.Base" { Requested = "^1.0.0"; Source = "Local"; }'
    initial_tools = publish("Acme.Tools", "1.0.0",
                            'Import Acme.Base Version "^1.0.0"; Function Read(): Int32 { Return Acme.Base.Answer(); }',
                            dependency)
    project = root / "Application"
    project.mkdir()
    (project / "Smoke.test.rx").write_text(
        "Import Acme.Tools; Function Main(): Int32 { Return Acme.Tools.Read() - 41; }", encoding="ascii")
    (project / "Library.rx").write_text("Function Step(): Int32 { Return 1; }", encoding="ascii")
    (project / "Bridge.c").write_text('extern int step(void) __asm__("Robix.Step");\n'
                                    'int rx_Step(void) { return step(); }\n', encoding="ascii")
    (project / "Main.template").write_text(
        "Import Acme.Tools; Import Robix.Core; Extern Function Step(): Int32; "
        "ForeignContract Step = ThreadSafe; Function Main(): Int32 { Return Acme.Tools.Read() + Step(); }\n", encoding="ascii")
    (project / "Generate.py").write_text(
        "from pathlib import Path\nimport os\n"
        "Path(os.environ['ROBIX_TASK_OUTPUT']).write_bytes(Path('Main.template').read_bytes())\n", encoding="ascii")
    (project / "Native.rxp").write_text(f'Toolchain Native {{ HostTarget = "{target}"; LLVMVersion = "{llvm}"; '
                                         'NativeProfile = "Development"; Cpu = "Generic"; }', encoding="ascii")

    manifest = project / "Application.rxp"
    text = f"""Project Application {{
    // Formatting and comments outside the resolution belong to the author.
    ToolchainFile = "Native.rxp";
    Test = "Smoke.test.rx";
    Repository Local {{ Location = "../Repository"; }}
    Dependency "Acme.Tools" {{ Requested = "^1.0.0"; Source = "Local"; }}
    Dependency "Robix.Core" {{ Requested = "^1.0.0"; Source = "Official"; }}
    Target "{target}" {{ NativeProfile = "Debug"; }}
    Task Generate {{ Command = "python"; Argument = "Generate.py"; Input = "Generate.py";
        Input = "Main.template"; Output = "Generated.rx"; }}
    Task Bridge {{ Command = "clang"; Argument = "-c"; Argument = "Bridge.c"; Argument = "-o";
        Argument = "{{Output}}"; Input = "Bridge.c"; Output = "Bridge.o"; }}
    Artifact Library {{ Entry = "Library.rx"; Emit = "Static"; Output = "Library.a"; }}
    Artifact App {{ Entry = "Build/Generated.rx"; Emit = "Executable"; Output = "Program{EXT}";
        LinkObject = "Build/Bridge.o"; LinkArtifact = "Library"; }}
    Artifact Foreign {{ Entry = "DoesNotExist.rx"; ForTarget = "fixture-target"; }}
}}
"""
    raw = text.replace("\n", "\r\n").encode("utf-8-sig")
    manifest.write_bytes(raw)
    blocked = invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed, status=1)
    assert "run restore" in blocked.stderr and manifest.read_bytes() == raw
    restored = json.loads(invoke(build_dir, "restore", manifest, "--InstalledRoot", installed).stdout)
    record = restored[str(manifest)]
    assert record["Acme.Base"]["Integrity"] == initial_base["Integrity"]
    assert record["Acme.Tools"]["Integrity"] == initial_tools["Integrity"]
    assert record["Robix.Core"]["Resolved"] == "1.0.0"
    locked = manifest.read_bytes()
    assert locked.startswith(raw[:raw.rfind(b"}")]) and b"\r\n    Resolution " in locked
    assert locked.count(b"\n") == locked.count(b"\r\n")
    assert (installed / "Acme.Base/1.0.0/Package.rx").is_file()
    assert (installed / "Acme.Tools/1.0.0/Package.rxp").is_file()

    cold = invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed, "--Jobs", "3")
    assert sum(line.endswith(" Built") for line in cold.stdout.splitlines()) == 4, cold.stdout
    output = project / "Build" / ("Program" + EXT)
    assert subprocess.run([output]).returncode == 42
    warm = invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed, "--Jobs", "3")
    assert sum(line.startswith("Application/") and line.endswith(" Cached") for line in warm.stdout.splitlines()) == 4, warm.stdout
    test = invoke(build_dir, "test", manifest, "--InstalledRoot", installed, "--Jobs", "2", "--NoCache")
    assert "Passed" in test.stdout
    assert "Cached" in invoke(build_dir, "test", manifest, "--InstalledRoot", installed).stdout
    smoke = project / "Smoke.test.rx"
    old = smoke.read_bytes()
    smoke.write_text("Function Main(): Int32 { Return 7; }", encoding="ascii")
    invoke(build_dir, "test", manifest, "--InstalledRoot", installed, status=7)
    smoke.write_bytes(old)
    (project / "Main.template").write_bytes((project / "Main.template").read_bytes() + b"\n")
    incremental = invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed)
    assert "Application/Generate Built" in incremental.stdout and "Application/Library Cached" in incremental.stdout

    newer = base("1.1.0", 42)
    invoke(build_dir, "restore", manifest, "--InstalledRoot", installed)
    assert manifest.read_bytes() == locked
    assert not (installed / "Acme.Base/1.1.0").exists()
    fresh = root / "Fresh/Packages/Installed"
    invoke(build_dir, "restore", manifest, "--InstalledRoot", fresh)
    assert (fresh / "Acme.Base/1.0.0/Package.rx").is_file() and not (fresh / "Acme.Base/1.1.0").exists()
    explicit = invoke(build_dir, "install", "Acme.Base", "--Manifest", manifest, "--Source", "Local",
                      "--Version", "1.1.0", "--InstalledRoot", installed)
    assert json.loads(explicit.stdout)["Acme.Base"]["Integrity"] == newer["Integrity"]
    assert (installed / "Acme.Base/1.0.0").exists() and (installed / "Acme.Base/1.1.0").exists()
    invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed)
    assert subprocess.run([output]).returncode == 42
    pinned_source = installed / "Acme.Base/1.0.0/Package.rx"
    pristine = pinned_source.read_bytes()
    pinned_source.write_bytes(pristine.replace(b"Return 41", b"Return 99"))
    tampered = invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed, status=1)
    assert "integrity mismatch" in tampered.stderr
    independent = project / "Independent.test.rx"
    independent.write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    tested = invoke(build_dir, "test", smoke, independent, "--InstalledRoot", installed, status=1)
    assert "Smoke.test.rx Blocked" in tested.stdout and "integrity mismatch" in tested.stdout
    assert "Independent.test.rx Passed" in tested.stdout
    pinned_source.write_bytes(pristine)

    invoke(build_dir, "restore", manifest, "--InstalledRoot", installed, "--Update")
    assert b'1.1.0' in manifest.read_bytes()
    shutil.rmtree(project / "Build")
    assert "pre-build tests failed" in invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed, status=1).stderr
    assert not output.exists()
    smoke.write_bytes(old.replace(b" - 41", b" - 42"))
    invoke(build_dir, "build", manifest, "--TrustBuild", manifest, "--InstalledRoot", installed)
    assert subprocess.run([output]).returncode == 43
    assert (installed / "Acme.Base/1.0.0").is_dir()
    assert not list(project.glob("*.rxlock")) and not list(project.glob("*.lock"))

    workspace = root / "Workspace.rxp"
    workspace.write_text('Workspace Suite { Member = "Application/Application.rxp"; }', encoding="ascii")
    invoke(build_dir, "build", workspace, "--TrustBuild", manifest, "--InstalledRoot", installed)
    bad = root / "Bad.rxp"
    bad.write_text('Project Bad { Repository Private { Location = "https://name:unlogged@example.invalid/"; } }',
                   encoding="ascii")
    refused = invoke(build_dir, "check", bad, status=1)
    assert "without credentials" in refused.stderr and "unlogged" not in refused.stderr
    bad.write_text('Project Bad { Task Invalid { Command = "tool"; Argument = "--token=unlogged"; Output = "Output.rx"; } }',
                   encoding="ascii")
    refused = invoke(build_dir, "check", bad, status=1)
    assert "through the environment" in refused.stderr and "unlogged" not in refused.stderr

    # Exercise authentication without contacting any external repository.
    private = Store(installed, ROOT / "Packages/Builtin", manifest, {"Repository": {
        "Private": {"Location": "https://example.invalid/packages", "CredentialEnvironment": "ROBIX_TEST_CREDENTIAL"}}})
    with patch.dict(os.environ, {"ROBIX_TEST_CREDENTIAL": "fixture-secret"}), patch("PackageStore.build_opener") as opener:
        stream = opener.return_value.open.return_value.__enter__.return_value
        stream.read.return_value = b'["1.0.0"]'
        assert private.versions("Acme.Base", "Private") == ["1.0.0"]
        request = opener.return_value.open.call_args.args[0]
        assert request.get_header("Authorization") == "Bearer fixture-secret"
        assert isinstance(opener.call_args.args[0], NoRedirect)

    barrier = Barrier(2, timeout=5)
    def parallel_job(name):
        if name in {"A", "B"}:
            barrier.wait()
        return name
    assert schedule({"A": set(), "B": set(), "C": {"A", "B"}}, 2, parallel_job) == {"A": "A", "B": "B", "C": "C"}


if __name__ == "__main__":
    exercise(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 20 version locks, integrity, project jobs and caching checks passed")
