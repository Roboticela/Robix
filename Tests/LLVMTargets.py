"""Validate LLVM machines, module configuration, and interpreter link compatibility."""
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Targets
from TargetSupport import object_machine


def verify(build, work):
    work.mkdir()
    emitter = Layout.tool(build, "EmitObject")
    host = Targets.host_identity().platform

    def command(*args, status=0):
        result = subprocess.run([*args], capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
        return result.stdout if status == 0 else result.stderr

    ir = work / "Program.ll"
    ir.write_text("; robix.packages\ndefine i32 @main() { ret i32 0 }\n", encoding="ascii")
    for name, target in Targets.TARGETS.items():
        machine = json.loads(command(emitter, "--TargetInfo", "--Target", name))
        triple = Targets.llvm_triple(name)
        layout = machine["DataLayout"]
        assert machine["TargetTriple"] == triple
        assert ("m:w" if target.object_format == "COFF" else "m:e") in layout
        assert (machine["Cpu"], machine["Features"], machine["Relocation"]) == ("generic", "", "PIC")
        configured = work / f"{name}.ll"
        command(emitter, "--Prepare", ir, configured, "--Target", name)
        text = configured.read_text(encoding="utf-8")
        assert f'target triple = "{triple}"' in text and f'target datalayout = "{layout}"' in text
        assert "; robix.packages" in text.splitlines()
        obj = configured.with_suffix(".o")
        command(emitter, configured, obj, "--Target", name)
        assert object_machine(obj.read_bytes(), target)

    aliases = {"amd64-windows-msvc19.43": "WindowsX64", "arm64-linux-gnu": "LinuxARM64",
               "aarch64-none-unknown-elf": "BareMetalARM64"}
    for alias, name in aliases.items():
        assert Targets.llvm_triple(alias) == json.loads(command(emitter, "--TargetInfo", "--Target", alias))["TargetTriple"]
        assert Targets.llvm_triple(alias) == Targets.llvm_triple(name)
    for triple in ("mips64-unknown-linux-gnu", "x86_64-unknown-linux-musl", "x86_64--windows-msvc"):
        assert "Target003" in command(emitter, "--TargetInfo", "--Target", triple, status=1)

    native = json.loads(command(emitter, "--TargetInfo", "Aggressive", "Native"))
    assert native["Cpu"] != "generic" and native["Features"] and native["Optimization"] == "Aggressive"
    foreign = "LinuxX64" if host.system == "Windows" else "WindowsX64"
    assert "Native CPU requires" in command(emitter, "--TargetInfo", "Default", "Native", "--Target", foreign, status=1)
    firmware = work / "Static.o"
    command(emitter, ir, firmware, "None", "Generic", "--Target", "BareMetalX64", "--Relocation", "Static",
            "--CodeModel", "Small")
    assert object_machine(firmware.read_bytes(), Targets.TARGETS["BareMetalX64"])
    options = json.loads(command(emitter, "--TargetInfo", "None", "Generic", "--Relocation", "Static", "--CodeModel", "Small"))
    assert (options["Relocation"], options["CodeModel"], options["Optimization"]) == ("Static", "Small", "None")

    interpreter = Layout.tool(build, "Robix")
    command(interpreter, ir, "--RunIR", "--TrustIR")
    for module in (work / f"{foreign}.ll", work / "WrongLayout.ll"):
        if module.name == "WrongLayout.ll":
            module.write_text('target datalayout = "E-p:32:32"\ndefine i32 @main() { ret i32 0 }\n', encoding="ascii")
        output = work / "Rejected.o"
        assert "Target002" in command(emitter, module, output, status=1) and not output.exists()
        assert "Target002" in command(interpreter, module, "--RunIR", "--TrustIR", "--Json", status=1)

    runtime = work / "IncompatibleRuntime"
    runtime.mkdir()
    for binary in (interpreter, emitter):
        shutil.copy2(binary, runtime / binary.name)
    for name in Layout.RUNTIME_IR:
        shutil.copy2(Layout.support(build, name), runtime / name)
    memory = runtime / "InterpreterMemory.ll"
    broken = re.sub(r'(?m)^target datalayout = "[^"]+"$', 'target datalayout = "E-p:32:32"',
                    memory.read_text(encoding="utf-8"))
    memory.write_text(broken, encoding="utf-8")
    assert "Target002" in command(runtime / interpreter.name, ir, "--RunIR", "--TrustIR", "--Json", status=1)

    source = work / "Source.rx"
    source.write_text("Function Main(): Int32 { Return 0; }\n", encoding="ascii")
    outputs = [work / "Native.ll", work / "Managed.ll"]
    command(Layout.tool(build, "Robixc"), source, outputs[0], "--Emit", "IR")
    command(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build,
            "compile", source, outputs[1], "--Emit", "ir")
    for output in outputs:
        text = output.read_text(encoding="utf-8")
        assert f'target triple = "{native["TargetTriple"]}"' in text
        assert f'target datalayout = "{native["DataLayout"]}"' in text


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Six LLVM machines, normalized module metadata, and pre-link ABI rejection passed")
