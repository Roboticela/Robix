"""Exercise registered target identities and separate planned support from code generation."""
from dataclasses import replace
import json
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Targets
import TargetSupport
from Formats import FormatError, native_artifacts


def verify(build, work):
    work.mkdir()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)

    def command(*args, status=0):
        result = subprocess.run([*cli, *args], capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result.stdout if status == 0 else result.stderr

    expected = {
        "WindowsX64": ("Windows", "X64", "Hosted", "MSVC", "COFF", "PE32+", "Initial"),
        "WindowsARM64": ("Windows", "ARM64", "Hosted", "MSVC", "COFF", "PE32+", "Planned"),
        "LinuxX64": ("Linux", "X64", "Hosted", "GNU", "ELF", "ELF64", "Initial"),
        "LinuxARM64": ("Linux", "ARM64", "Hosted", "GNU", "ELF", "ELF64", "Planned"),
        "BareMetalX64": ("BareMetal", "X64", "Freestanding", "SysV", "ELF", "ELF64", "Planned"),
        "BareMetalARM64": ("BareMetal", "ARM64", "Freestanding", "AAPCS64", "ELF", "ELF64", "Planned"),
    }
    report = json.loads(command("platforms"))
    assert [row["name"] for row in report["Targets"]] == list(expected)
    host = report["Host"]["name"]
    assert report["RegistryVersion"] == 2
    assert report["Target"]["availability"] == "Operational"
    for row in report["Targets"]:
        name = row["name"]
        keys = ("system", "architecture", "environment", "abi", "object_format", "executable_format", "status")
        assert tuple(row[key] for key in keys) == expected[name]
        assert (row["pointer_width"], row["endianness"]) == (64, "Little")
        assert (row["instruction_set"], row["processor_baseline"]) == (
            ("X86_64", ["SSE2"]) if row["architecture"] == "X64" else ("AArch64", ["A64"]))
        assert row["processor_extensions"] and row["debug_information"] == ["DWARF"]
        assert all(row[key] for key in ("runtime_requirements", "linker_requirements", "installation_support"))
        assert row["availability"] == ("Operational" if name == host else
                                       "Planned" if row["status"] == "Planned" else "HostOnly")
        roles = {library["role"] for library in row["library_formats"]}
        assert roles == ({"Static", "Import", "Shared"} if row["system"] == "Windows" else
                         {"Static", "Shared"} if row["system"] == "Linux" else {"Static"})

    aliases = {"amd64-windows-msvc19.43.34809": "WindowsX64", "arm64-linux-gnu": "LinuxARM64",
               "aarch64-unknown-none-elf": "BareMetalARM64"}
    for alias, name in aliases.items():
        assert Targets.identify(alias) == Targets.TARGETS[name]
    for name in ("windowsx64", "x86_64-unknown-linux-musl", "x86_64-w64-windows-gnu"):
        assert Targets.identify(name) is None
    for name in ("WindowsARM64", "LinuxARM64"):
        target = Targets.TARGETS[name]
        native = Targets.Host(target.system, "ARM64", "ARM64")
        with patch.object(Targets, "host_identity", return_value=native), patch.object(
                Targets.subprocess, "check_output", return_value=target.triple):
            assert Targets.hosted_target(target.triple) == target
            assert Targets.describe(target, target)["availability"] == "Operational"
        with patch.object(Targets, "host_identity", return_value=replace(native, process_architecture="X64")):
            try:
                Targets.hosted_target(target.triple)
            except FormatError as error:
                assert "Host001" in str(error)
            else:
                raise AssertionError("an emulated x64 process was accepted as a native ARM64 host")

    extra = replace(Targets.TARGETS["BareMetalX64"], name="ExampleRISCV64",
                    triple="riscv64-unknown-example-elf", system="Example", architecture="RISCV64", machine_id=243)
    registry = Targets.register_targets(*Targets.TARGETS.values(), extra)
    with patch.object(Targets, "TARGETS", registry):
        assert Targets.identify("riscv64-example-elf") == extra
    for invalid in (replace(extra, name="exampleRISCV64"), replace(extra, name="Windowsx64"),
                    replace(extra, triple="amd64-none-elf")):
        try:
            Targets.register_targets(*Targets.TARGETS.values(), invalid)
        except ValueError:
            pass
        else:
            raise AssertionError("invalid or duplicate target was registered")

    assembly = work / "Probe.s"
    assembly.write_text(".text\n.globl Probe\nProbe:\n    ret\n", encoding="ascii")
    source = work / "Probe.rx"
    source.write_text("Function Main(): Int32 { Return 0; }\n", encoding="ascii")
    for name, target in Targets.TARGETS.items():
        obj = work / (name + Targets.artifact_suffix("object", target))
        command("compile", assembly, obj, "--Emit", "object", "--Target", name, "--TrustedAssembly")
        assert TargetSupport.object_machine(obj.read_bytes(), target)
        if name == host:
            continue
        output = work / (name + "Robix" + Targets.artifact_suffix("object", target))
        assert "Target002" in command("compile", source, output, "--Emit", "object", "--Target", name, status=1)
        assert not output.exists()

    bare = Targets.TARGETS["BareMetalARM64"]
    assert json.loads(command("platforms", "--Target", bare.name))["Runtime"] == "Freestanding"
    assert "Target002" in command("platforms", "--Target", bare.name, "--Runtime", "Hosted", status=1)
    assert Targets.package_artifact_name("Vendor.Support", bare.name, "Static") == "Vendor.Support.BareMetalARM64.a"
    try:
        native_artifacts({"NativeArtifact": {"Bad": {"TargetName": bare.name, "Role": "Shared",
                                                    "File": "Vendor.Support.BareMetalARM64.so"}}})
    except FormatError:
        pass
    else:
        raise AssertionError("a bare-metal shared library was accepted")
    support = TargetSupport.catalog(Targets.TARGETS[host], cross=[bare.name])
    row = support["Targets"][bare.name]
    assert row["Availability"] == "Configured" and row["Descriptor"]["availability"] == "Planned"
    assert row["SDK"] is None and not row["RuntimeIr"] and row["RuntimeLibrary"] is None


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Six target descriptors, LLVM aliases, object identities, and planned availability passed")
