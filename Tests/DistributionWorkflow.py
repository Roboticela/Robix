"""Verify release layout, relocation, compatibility metadata and output naming."""
import json
import hashlib
import os
from pathlib import Path
import shutil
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
    documented = work / "With Documentation"
    documented_release = json.loads(command("distribute", documented, "--IncludeDocumentation").stdout)
    assert documented_release["DocumentationFiles"] == ["Installation.md"]
    assert (documented / "Documentation/Installation.md").read_bytes() == (
        ROOT / "Documentation/Guides/Installation.md").read_bytes()
    assert json.loads(command("check-distribution", documented).stdout) == documented_release
    installed = staged.rename(work / "Relocated Toolchain")
    assert set(path.name for path in installed.iterdir()) == {"Bin", "Packages", "Shared", "Library", "Documentation"}
    assert not list((installed / "Documentation").iterdir())
    assert not list((installed / "Packages/Installed").iterdir())
    assert set(path.name for path in (installed / "Bin").iterdir()) == {"Robix" + EXT, "Robixc" + EXT}
    assert (installed / "Packages/Builtin/Robix.Core/Packages.md").is_file()
    assert (installed / "Packages/Builtin/Robix.Core/Core.test.rx").is_file()
    assert release["BuiltinPackages"]["Robix.Core"] == "1.0.0"
    assert release["ToolchainRelease"] == "1.0.0"
    assert release["LayoutVersion"] == 2
    assert (installed / "Shared/Toolchain.id").is_file()
    assert (installed / "Shared/LLVM/License.txt").stat().st_size > 1000
    assert release["BuildProvenance"]["CompilerGeneration"] == "Stage0"
    assert release["NativeDependencies"]

    tools = installed / "Bin"
    cli = installed / "Shared/Toolchain/Build.py"
    robix = tools / ("Robix" + EXT)
    path_env = dict(os.environ, PATH=str(tools) + os.pathsep + os.environ.get("PATH", ""))
    for name in ("Robix", "Robixc"):
        resolved = shutil.which(name + EXT, path=path_env["PATH"])
        assert resolved and Path(resolved) == tools / (name + EXT)
        identity = json.loads(invoke(resolved, "--Version", "--Json", cwd=work, env=path_env).stdout)
        assert identity["Tool"] == name and identity["Target"] == HOST and identity["RuntimeAbi"] == "1"
        assert identity["Version"] == release["ToolchainRelease"]
        assert identity["ReleaseChannel"] == release["ReleaseChannel"]
        assert identity["BootstrapAbi"] == release["BootstrapAbi"]
    assert "Robix.Core" in invoke(robix, "Package", "List", cwd=work).stdout
    invoke(robix, "New", "GeneratedProject", cwd=work)
    invoke(robix, work / "GeneratedProject/Source/Main.rx")
    assert not any((cli.parent / name).exists() for name in (
        "Repository.py", "Foundation.py", "Phase2.py", "Specification.py", "Stage.py",
    ))
    assert "development checkout" in invoke(sys.executable, cli, "distribute", work / "Other", status=1).stderr
    benchmark = invoke(sys.executable, cli, "benchmark", "--Rounds", "1", "--Iterations", "1000000")
    assert json.loads(benchmark.stdout)["Checksum"] == 2873455488
    source = work / "Program.rx"
    lookalike = work / "Packages/Robix"
    lookalike.mkdir(parents=True)
    (lookalike / "Core.rx").write_text("incorrect package content", encoding="ascii")
    source.write_text("Import Robix.Core; Function Main(): Int32 { Return 42; }", encoding="ascii")
    invoke(tools / ("Robix" + EXT), source, status=42)
    invoke(tools / ("Robixc" + EXT), source)
    program = work / "Build" / "Program" / HOST / ("Program" + EXT)
    invoke(program, status=42)
    assert "outside the Robix installation" in invoke(tools / ("Robixc" + EXT), source, installed / "Library" / ("Out" + EXT), status=1).stderr
    for artifact in (("Object", "User.obj" if WINDOWS else "User.o"), ("Executable", "User" + EXT)):
        assert "outside the Robix installation" in command(
            "compile", source, installed / "Library" / artifact[1], "--Emit", artifact[0].lower(), status=1).stderr
    forbidden = installed / "Library/Packages"
    forbidden.mkdir()
    assert "unapproved components" in command("check-distribution", installed, status=1).stderr
    forbidden.rmdir()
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
    invoke(work / "Build" / "App" / HOST / ("App" + EXT), status=42)
    assert release == json.loads(invoke(sys.executable, cli, "check-distribution", installed).stdout)

    toolchain = work / "Native.rxp"
    toolchain.write_text('Toolchain Native { RuntimeAbi = "2"; }', encoding="ascii")
    project.write_text('Project App { Entry = "Program.rx"; ToolchainFile = "Native.rxp"; }', encoding="ascii")
    assert "requires RuntimeAbi 2" in invoke(sys.executable, cli, "build", project, status=1).stderr

    compact = work / "Robix Minimal"
    compact_release = json.loads(command("distribute", compact, "--Minimal").stdout)
    assert compact_release["MinimalTargetSupport"]
    target_support = json.loads((compact / "Shared/Targets.json").read_text(encoding="utf-8"))
    assert target_support["Targets"][HOST]["Role"] == "HostRequired"
    assert all(row["Availability"] == "Omitted" and not (compact / "Shared" / name).exists()
               for name, row in target_support["Targets"].items() if name != HOST)
    source.write_text("Import Robix.Core; Function Main(): Int32 { Return 42; }", encoding="ascii")
    invoke(compact / "Bin" / ("Robix" + EXT), source, status=42)
    cross_stage = work / "Robix Cross"
    cross_name = "LinuxARM64" if WINDOWS else "WindowsARM64"
    cross_release = json.loads(command("distribute", cross_stage, "--Minimal", "--CrossTarget", cross_name,
                                       "--CrossTarget", "BareMetalX64").stdout)
    assert cross_release["CrossTargets"] == ["BareMetalX64", cross_name]
    assert cross_release["TargetRegistryVersion"] == 2 and cross_release["SupportedTargets"]["BareMetalX64"] == "Planned"
    catalog_path = cross_stage / "Shared/Targets.json"
    original_catalog = catalog_path.read_bytes()
    catalog = json.loads(original_catalog)
    bare = catalog["Targets"]["BareMetalX64"]
    assert bare["Availability"] == "Configured" and bare["Descriptor"]["availability"] == "Planned"
    assert bare["SDK"] is None and (cross_stage / "Shared/BareMetalX64/Toolchain.rxp").is_file()
    assert (cross_stage / "Shared" / cross_name / "Toolchain.rxp").is_file()
    assert not (cross_stage / "Shared" / cross_name / "Host.ll").exists()
    bare["Descriptor"]["availability"] = "Operational"
    catalog_path.write_text(json.dumps(catalog), encoding="utf-8")
    cross_manifest = cross_stage / "Shared/Distribution.json"
    original_manifest = cross_manifest.read_bytes()
    cross_release["Sha256"]["Shared/Targets.json"] = hashlib.sha256(catalog_path.read_bytes()).hexdigest()
    cross_manifest.write_text(json.dumps(cross_release), encoding="utf-8")
    assert "incompatible target-support inventory" in command("check-distribution", cross_stage, status=1).stderr
    catalog_path.write_bytes(original_catalog)
    cross_manifest.write_bytes(original_manifest)

    identity = compact / "Shared/Toolchain.id"
    old_identity = identity.read_bytes()
    identity.write_bytes(old_identity.replace(b"RuntimeAbi=1", b"RuntimeAbi=2"))
    assert "incompatible Robix installation" in invoke(
        compact / "Bin" / ("Robixc" + EXT), "--Version", status=1).stderr
    identity.write_bytes(old_identity)
    runtime = compact / "Shared" / HOST / "InterpreterMemory.ll"
    original = runtime.read_bytes()
    runtime.write_bytes(original.replace(b'"x86_64-', b'"aarch64-', 1))
    assert "incompatible Robix runtime support" in invoke(
        compact / "Bin" / ("Robix" + EXT), source, status=1).stderr
    runtime.write_bytes(original)
    runtime_archive = compact / "Library" / HOST / ("RobixRuntime-" + HOST + (".lib" if WINDOWS else ".a"))
    original_archive = runtime_archive.read_bytes()
    offset = 8
    while original_archive[offset:offset + 16].strip() in {b"/", b"//", b"/SYM64/"}:
        length = int(original_archive[offset + 48:offset + 58])
        offset += 60 + length + length % 2
    machine = offset + 60 + (0 if WINDOWS else 18)
    wrong = b"\x64\xaa" if WINDOWS else b"\xb7\x00"
    runtime_archive.write_bytes(original_archive[:machine] + wrong + original_archive[machine + 2:])
    assert "incompatible Robix runtime" in invoke(
        compact / "Bin" / ("Robixc" + EXT), "--Version", status=1).stderr
    runtime_archive.write_bytes(original_archive)
    target_id = compact / "Shared" / HOST / "Target.id"
    target_id.rename(target_id.with_suffix(".bak"))
    assert "incomplete Robix installation" in invoke(
        compact / "Bin" / ("Robixc" + EXT), "--Version", status=1).stderr
    target_id.with_suffix(".bak").rename(target_id)
    sdk = compact / "Shared" / HOST / "Sdk/Unexpected.h"
    sdk.parent.mkdir()
    sdk.write_bytes(b"unapproved SDK asset")
    compact_release["Sha256"][sdk.relative_to(compact).as_posix()] = hashlib.sha256(sdk.read_bytes()).hexdigest()
    (compact / "Shared/Distribution.json").write_text(json.dumps(compact_release), encoding="utf-8")
    assert "development-only sources" in command("check-distribution", compact, status=1).stderr
    sdk.rename(sdk.with_suffix(".lib"))
    new_sdk = sdk.with_suffix(".lib")
    compact_release["Sha256"][new_sdk.relative_to(compact).as_posix()] = compact_release["Sha256"].pop(
        sdk.relative_to(compact).as_posix())
    (compact / "Shared/Distribution.json").write_text(json.dumps(compact_release), encoding="utf-8")
    assert "unapproved native files or SDK content" in command("check-distribution", compact, status=1).stderr

    tampered = repeated / "Shared" / HOST / "Host.ll"
    tampered.write_bytes(tampered.read_bytes() + b"\n; outdated support file\n")
    assert "integrity mismatch" in command("check-distribution", repeated, status=1).stderr
    shutil.copyfile(repeated / "Library" / HOST / ("Seed" + EXT), repeated / "Bin" / ("Robixc" + EXT))
    assert "expected a native" in command("check-distribution", repeated, status=1).stderr
    (repeated / "Bin" / ("Robixc" + EXT)).write_bytes(b"#!/bin/sh\nexit 0\n")
    assert "expected a native" in command("check-distribution", repeated, status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 24 distribution layout, relocation, artifact names and compatibility passed")
