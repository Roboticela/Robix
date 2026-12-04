"""Exercise hosted targets, project categories and runtime policies through the build driver."""
import ctypes
import json
import os
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
WINDOWS = os.name == "nt"
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Formats import FormatError
import Layout
import Targets


def verify(build, work):
    def command(*args, success=True):
        process = subprocess.run([sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, *args],
                                 text=True, capture_output=True, timeout=90)
        assert (process.returncode == 0) == success, (args, process.stdout, process.stderr)
        return process.stdout if success else process.stderr

    def write(relative, source):
        path = work / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source, encoding="ascii")
        return path

    platforms = json.loads(command("platforms"))
    targets = {target["name"]: target for target in platforms["Targets"]}
    assert targets["WindowsX64"]["abi"] == "MSVC" and targets["LinuxX64"]["abi"] == "GNU"
    assert all(targets[name]["status"] == "Planned" for name in ("WindowsARM64", "LinuxARM64"))
    host = "WindowsX64" if WINDOWS else "LinuxX64"
    assert platforms["Host"]["name"] == host and "Release" in platforms["Profiles"]
    assert platforms["Target"]["name"] == host and platforms["Runtime"] == "Hosted"
    assert platforms["HostIdentity"] == {"system": "Windows" if WINDOWS else "Linux",
                                        "architecture": "X64", "process_architecture": "X64"}
    assert platforms["BuildPlatform"] == platforms["HostIdentity"]
    assert targets["WindowsX64"]["instruction_set"] == "X86_64" and targets["WindowsX64"]["object_format"] == "COFF"
    assert targets["LinuxARM64"]["instruction_set"] == "AArch64" and targets["LinuxARM64"]["object_format"] == "ELF"
    selected = json.loads(command("platforms", "--Target", "LinuxARM64", "--Runtime", "Freestanding", "--Profile", "MinSize"))
    assert (selected["Target"]["name"], selected["Runtime"], selected["Profile"]) == ("LinuxARM64", "Freestanding", "MinSize")
    assert "Target001" in command("platforms", "--Target", "UnknownTarget", success=False)
    emulated = Targets.Host("Windows" if WINDOWS else "Linux", "ARM64", "X64")
    with patch.object(Targets, "host_identity", return_value=emulated):
        try:
            Targets.hosted_target(platforms["HostTriple"])
        except FormatError as error:
            assert "Host001" in str(error) and "X64 process architecture" in str(error)
        else:
            raise AssertionError("emulated host incorrectly selected the process ABI")

    native = Layout.tool(build, "Robixc")
    version = json.loads(subprocess.check_output([native, "--Version", "--Json"]))
    assert version["HostArchitecture"] == version["ProcessArchitecture"] == "X64"
    probe = write("Identity/Main.rx", "Function Main(): Int32 { Return 0; }\n")
    object_name = work / ("Native.obj" if WINDOWS else "Native.o")
    subprocess.run([native, probe, object_name, "--Emit", "Object", "--Target", platforms["HostTriple"]], check=True)
    foreign = "LinuxX64" if WINDOWS else "WindowsX64"
    rejected = subprocess.run([native, probe, object_name, "--Emit", "Object", "--Target", foreign, "--Json"],
                              capture_output=True, text=True)
    assert rejected.returncode == 1 and json.loads(rejected.stderr)["Code"] == "Target002"
    for name, metadata in (("ForeignTriple", f'target triple = "{targets[foreign]["triple"]}"'),
                           ("ForeignLayout", 'target datalayout = "E-p:32:32"')):
        ir = write(f"Identity/{name}.ll", metadata + "\ndefine i32 @main() { ret i32 0 }\n")
        output = work / f"{name}.o"
        result = subprocess.run([Layout.tool(build, "EmitObject"), ir, output], capture_output=True, text=True)
        assert result.returncode == 1 and "Target002" in result.stderr and not output.exists()
    assembly = write("Identity/Probe.s", ".text\n.globl Probe\nProbe:\n    ret\n")
    cross_object = work / "Cross.o"
    command("compile", assembly, cross_object, "--TrustedAssembly", "--Target", "LinuxARM64", "--Emit", "object")
    headers = subprocess.check_output(["llvm-readobj", "--file-headers", cross_object], text=True)
    assert "elf64-littleaarch64" in headers and "EM_AARCH64" in headers

    write("App/Main.rx", "Function Main(): Int32 { Return 42; }\n")
    write("App/Number.rx", "Function Number(): Int32 { Return 42; }\n")
    write("App/Native.rxp", f'Toolchain Native {{ HostTarget = "{host}"; TargetTriple = "{host}"; }}')
    manifest = write("App/App.rxp", f'''Project App {{
        Category = "Application"; Kind = "Network"; DefaultTarget = "{host}";
        Runtime = "Hosted"; Allocator = "System"; ToolchainFile = "Native.rxp";
        Target "{host}" {{ NativeProfile = "Release"; }}
        Artifact Program {{ Entry = "Main.rx"; Emit = "Executable"; }}
        Artifact Archive {{ Entry = "Number.rx"; Emit = "Static"; }}
        Artifact Library {{ Entry = "Number.rx"; Emit = "Shared"; ForTarget = "{host}"; }}
    }}''')
    config = json.loads(command("check", manifest))
    assert config["Kind"] == "Project" and config["ProjectKind"] == "Network"
    assert "planned" in command("build", manifest, "--Target", "LinuxARM64", success=False)
    command("build", manifest, "--Target", host)
    output = manifest.parent / "Build" / config["Name"] / host / "Profiles/Release"
    assert subprocess.run([output / ("Program" + (".exe" if WINDOWS else ""))]).returncode == 42
    assert subprocess.check_output(["llvm-ar", "t", output / "Libraries/Static" / ("Archive" + (".lib" if WINDOWS else ".a"))]).strip()
    library = ctypes.CDLL(str(output / "Libraries/Shared" / ("Library" + (".dll" if WINDOWS else ".so"))))
    assert getattr(library, "Robix.Number")() == 42
    if WINDOWS:
        import _ctypes
        _ctypes.FreeLibrary(library._handle)
    write("App/Native.rxp", 'Toolchain Native { TargetTriple = "LinuxARM64"; }')
    assert "toolchain targets" in command("build", manifest, "--TrustBuild", manifest, success=False)
    write("App/Native.rxp", 'Toolchain Native { Linker = "RobixFixtureMissingLinker"; }')
    assert "linker does not exist" in command("build", manifest, "--TrustBuild", manifest, success=False)
    bad_root = 'Sdk' if WINDOWS else 'Sysroot'
    write("App/Native.rxp", f'Toolchain Native {{ {bad_root} = "MissingRoot"; }}')
    assert bad_root in command("build", manifest, "--TrustBuild", manifest, success=False)
    if WINDOWS:
        write("App/Native.rxp", 'Toolchain Native { Linker = "lld-link"; }')
        command("build", manifest, "--TrustBuild", manifest)

    write("Canvas/Main.rx", "Function Main(): Int32 { Return 0; }\n")
    minimal = write("Canvas/Canvas.rxp", 'Project Shape { Category = "Canvas"; Entry = "Main.rx"; }')
    command("build", minimal)
    categories = work / "Categories"
    categories.mkdir()
    variants = categories / "Category.rxp"
    for category, kinds in (("Application", ("Console", "Window", "Network")),
                            ("Bedrock", ("Kernel", "OS", "BIOS", "Driver", "Bootloader", "Firmware"))):
        for kind in kinds:
            variants.write_text(f'Project Check {{ Category = "{category}"; Kind = "{kind}"; }}')
            command("check", variants)
    variants.write_text('Project Check { Category = "Canvas"; Kind = "Console"; }')
    assert "invalid project Kind" in command("check", variants, success=False)
    variants.write_text('Project Check { Category = "Application"; Kind = "Window"; Entry = "Window.rxu"; }')
    assert "reserved for future development" in command("check", variants, success=False)

    start = write("Raw/Start.rx", "Function Start(): Int32 { Return 42; }\n")
    bedrock = write("Raw/Image.rxp", '''Project Image {
        Category = "Bedrock"; Kind = "Firmware"; Allocator = "None";
        Artifact Image { Entry = "Start.rx"; Emit = "Raw"; EntryPoint = "Robix.Start"; }
    }''')
    command("build", bedrock)
    raw = (bedrock.parent / "Build" / "Image" / host / "Images/Image.bin").read_bytes()
    assert raw and raw[:4] not in {b"\x7fELF", b"MZ\x90\0"} and not raw.startswith(b"MZ")
    assert "Freestanding projects require native execution" in command("interpret", bedrock, success=False)
    command("compile", start, start.with_suffix(".bin"), "--Emit", "raw", "--EntryPoint", "Robix.Start")

    allocation = write("Policy/Allocate.rx", "Function Main(): Int32 { Var cell = Own(42); Return ReadCell(cell); }\n")
    assert "allocator policy forbids system allocation" in command("compile", allocation, "--Allocator", "None", success=False)
    for name in ("Robix", "Robixc"):
        tool = build / (name + (".exe" if WINDOWS else ""))
        denied = subprocess.run([tool, allocation, "--Allocator", "None"], capture_output=True, text=True)
        assert denied.returncode == 1 and "allocator policy forbids system allocation" in denied.stderr
    assert "System Allocator requires" in command("compile", allocation, "--Allocator", "System", "--Runtime", "Freestanding", success=False)
    external = write("Policy/External.rx", '''Extern Function Reserve(bytes: USize): Ptr?;
Extern Function Dispose(address: Ptr): Void;
Allocator Portable = Reserve, Dispose;
Function Start(): Int32 { Var cell = OwnWith(Portable, 42); Return ReadCell(cell); }
''')
    command("compile", external, "--Runtime", "Freestanding", "--Allocator", "External", "--Emit", "object")
    assert "forbids declaring an external allocator" in command("compile", external, "--Allocator", "None", "--Emit", "object", success=False)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 22 hosted targets, project categories, native outputs and allocator policies passed")
