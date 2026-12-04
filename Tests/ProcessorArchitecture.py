"""Verify processor descriptions, host detection, and portable-source guards."""
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Targets


def verify(build, work):
    work.mkdir()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    compiler, interpreter = (Layout.tool(build, name) for name in ("Robixc", "Robix"))

    def command(*args, status=0):
        result = subprocess.run([*args], capture_output=True, text=True, timeout=40)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result.stdout if status == 0 else result.stderr

    x64 = json.loads(command(*cli, "platforms", "--Target", "WindowsX64"))["Processor"]
    arm = json.loads(command(*cli, "platforms", "--Target", "LinuxARM64", "--DetectHardware"))
    aarch64 = arm["Processor"]
    expected = {
        "X64": (x64, ("RIP", "RSP", "RFLAGS"), "X86_64", [1, 15], "TotalStoreOrder"),
        "ARM64": (aarch64, ("PC", "SP", "NZCV"), "A64", [4, 4], "WeaklyOrdered"),
    }
    for architecture, (processor, names, isa, sizes, ordering) in expected.items():
        assert processor["architecture"] == architecture
        banks = {bank["category"] for bank in processor["registers"]}
        assert banks == {"Integer", "FloatingPoint", "Vector", "InstructionPointer", "StackPointer", "Status"}
        registers = {name: bank for bank in processor["registers"] for name in bank["registers"]}
        assert registers[names[0]]["width_bits"] == registers[names[1]]["width_bits"] == 64
        assert registers[names[2]]["category"] == "Status" and processor["status_flags"]
        assert processor["instruction_sets"] == [isa] and processor["instruction_size_bytes"] == sizes
        assert processor["instruction_alignment_bytes"] == sizes[0]
        assert processor["aligned_atomic_widths_bits"] == [8, 16, 32, 64]
        assert {"Load", "Store", "CompareExchange", "FetchAdd"} <= set(processor["atomic_operations"])
        assert processor["memory_ordering"] == ordering and processor["addressing_modes"]
        assert processor["baseline_features"] and processor["optional_features"]
        assert processor["privileged_instructions"] == "ExternalAssemblyOnly"
    assert any(bank["width_bits"] == 80 for bank in x64["registers"] if bank["category"] == "FloatingPoint")
    assert any(bank["width_bits"] == 256 and bank["feature"] == "AVX" for bank in x64["registers"])
    assert any(bank["width_bits"] == 128 and "V31" in bank["registers"] for bank in aarch64["registers"])
    assert arm["Target"]["availability"] == "Planned"
    assert x64["atomic_read_modify_write"] == "LockedInstructions"
    assert aarch64["atomic_read_modify_write"] == "ExclusiveLoadStore"
    assert x64["doubleword_compare_exchange_feature"] == "CX16"
    assert aarch64["doubleword_compare_exchange_feature"] == "LSE"

    assembly_probe = work / "InstructionWidths.s"
    assembly_probe.write_text(".text\n.globl Probe\nProbe:\n    nop\n    ret\n", encoding="ascii")
    for target, alignment in (("LinuxX64", 1), ("LinuxARM64", 4)):
        obj = work / f"{target}.o"
        command(*cli, "compile", assembly_probe, obj, "--Emit", "object", "--Target", target, "--TrustedAssembly")
        disassembly = command("llvm-objdump", "-d", obj)
        offsets = [int(offset, 16) for offset in re.findall(r"(?m)^\s*([0-9a-f]+):", disassembly)]
        assert offsets == [0, alignment], disassembly

    host = Targets.host_identity().platform
    features = json.loads(command(Layout.tool(build, "EmitObject"), "--TargetInfo", "Default", "Native"))
    actual = arm["Hardware"]
    assert actual["Architecture"] == host.architecture and actual["Host"] == host.name
    assert actual["Cpu"] == features["Cpu"]
    enabled = set(features["Features"].split(","))
    assert actual["Extensions"] == {name: "+" + Targets.LLVM_PROCESSOR_FEATURES[name] in enabled
                                    for name in Targets.PROCESSOR_MODELS[host.architecture].optional_features}

    source = work / "Access.rx"
    assembly = 'Function Main(): Int32 { Unsafe(Asm("nop", "", NoMemory, NoOwnership)); Return 0; }'
    for tool in (compiler, interpreter):
        source.write_text(assembly, encoding="ascii")
        assert "requires Permit Hardware" in command(tool, source, "--Verify", status=1)
        for instruction, constraints, diagnostic in (
            ("hlt", "", "privileged instructions"),
            ("movl %cr0, %eax", "", "privileged processor registers"),
            ("nop", "~{dr0}", "privileged processor registers"),
        ):
            source.write_text("Permit Hardware; " + assembly.replace('"nop", ""', f'"{instruction}", "{constraints}"'),
                              encoding="ascii")
            result = command(tool, source, "--Verify", status=1)
            assert diagnostic in result

    source.write_text("""Permit Hardware;
Function Main(): Int32 {
    Var buffer = Buffer(1);
    Unsafe {
        Var address = BufferAddress(buffer);
        AtomicStore(address, 40, Release);
        Var previous = AtomicAdd(address, 2, AcquireRelease);
        MemoryBarrier(Acquire);
        Return AtomicLoad(address, Relaxed) - 42;
    }
}
""", encoding="ascii")
    path = work / "Ordering.ll"
    command(compiler, source, path, "--Emit", "IR", "--Cpu", "Generic")
    ir = path.read_text(encoding="utf-8")
    assert all(operation in ir for operation in ("atomicrmw add", " acq_rel", "fence acquire", " monotonic", " release"))


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Processor banks, host LLVM features, portable atomic ordering and privileged assembly guards passed")
