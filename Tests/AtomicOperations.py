"""Verify typed atomics, target code generation, and concurrent-access diagnostics."""
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]

PROGRAM = """Permit Hardware;
StaticAssert(AtomicIsLockFree(UInt8) & AtomicIsLockFree(Int64), "native integers are lock-free");
StaticAssert(!AtomicIsLockFree(Float32), "unsupported type");
Function Main(): Int32 {
    [Align(16)] Var storage = Buffer(8);
    Unsafe {
        Var base = BufferAddress(storage);
        Var small = PointerTo(Offset(base, ISize(8)), UInt8);
        Var medium = PointerTo(Offset(base, ISize(10)), UInt16);
        Var large = PointerTo(Offset(base, ISize(16)), UInt64);
        AtomicStore(base, 40, Release);
        If (AtomicLoad(base, Acquire) != 40) { Return 1; }
        If (AtomicExchange(base, 1, AcquireRelease) != 40) { Return 2; }
        If (AtomicCompareExchange(base, 2, 3, Acquire, Relaxed)) { Return 3; }
        If (!AtomicCompareExchange(base, 1, 10, AcquireRelease, Acquire)) { Return 4; }
        If (AtomicAdd(base, 32, Relaxed) != 10) { Return 5; }
        AtomicStore(small, UInt8(255));
        If (AtomicAdd(small, UInt8(1), Relaxed) != UInt8(255) || AtomicLoad(small) != UInt8(0)) { Return 6; }
        AtomicStore(medium, UInt16(15));
        If (AtomicAnd(medium, UInt16(12), Relaxed) != UInt16(15) ||
            AtomicOr(medium, UInt16(2), Acquire) != UInt16(12) ||
            AtomicXor(medium, UInt16(7), Release) != UInt16(14)) { Return 7; }
        AtomicStore(large, UInt64(43), Release);
        If (AtomicSubtract(large, UInt64(1), AcquireRelease) != UInt64(43)) { Return 8; }
        If (AtomicLoad(large) != UInt64(42) || !AtomicCompareExchange(large, UInt64(42), UInt64(44))) { Return 9; }
        MemoryBarrier(SequentiallyConsistent);
        Return AtomicLoad(base);
    }
}
"""


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    seed, compiler, interpreter, emitter = (build / (name + suffix)
                                           for name in ("Seed", "Robixc", "Robix", "EmitObject"))
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    for target in ("WindowsX64", "LinuxX64", "WindowsARM64", "LinuxARM64", "BareMetalX64", "BareMetalARM64"):
        abi = json.loads(subprocess.check_output([*cli, "target-layout", "--Target", target], text=True, timeout=30))
        assert abi["Atomics"] == {"LockFreeWidths": [8, 16, 32, 64], "AddressSpace": 0, "NaturalAlignment": True}

    source = work / "Atomic.rx"
    source.write_text(PROGRAM, encoding="ascii")
    output = work / ("Atomic" + suffix)
    report = subprocess.run([compiler, source, output, "--MemoryReport"], capture_output=True, text=True,
                            check=True, timeout=45).stderr
    assert "native atomic operations=" in report
    assert subprocess.run([output], timeout=30).returncode == 42

    ir = work / "Arm64.ll"
    subprocess.run([seed, "--Freestanding", "--AbiTarget", "LinuxARM64", source, ir], check=True, timeout=30)
    lowered = ir.read_text(encoding="ascii")
    assert all(operation in lowered for operation in ("store atomic i64", "load atomic i8", "atomicrmw xchg",
                                                      "atomicrmw add", "atomicrmw sub", "atomicrmw xor",
                                                      "atomicrmw and", "atomicrmw or", "cmpxchg", "fence seq_cst"))
    assert "acq_rel acquire, align 4" in lowered and "seq_cst seq_cst, align 8" in lowered
    assembly = work / "Arm64.s"
    subprocess.run([emitter, "--Assembly", ir, assembly, "--Target", "LinuxARM64"], check=True, timeout=30)
    assert "ldar" in assembly.read_text(encoding="ascii") and "stlr" in assembly.read_text(encoding="ascii")

    checks = (
        (PROGRAM.replace("AcquireRelease, Acquire", "Release, Acquire"), "Atomic001"),
        (PROGRAM.replace("AcquireRelease, Acquire", "AcquireRelease, Release"), "Atomic001"),
        (PROGRAM.replace("AcquireRelease, Acquire", "AcquireRelease, SequentiallyConsistent"), "Atomic001"),
        (PROGRAM.replace("AcquireRelease, Acquire", "AcquireRelease"), "Atomic001"),
        (PROGRAM.replace("AtomicLoad(base, Acquire)", "AtomicLoad(base, Release)"), "Atomic001"),
        (PROGRAM.replace("AtomicStore(base, 40, Release)", "AtomicStore(base, 40, Acquire)"), "Atomic001"),
        (PROGRAM.replace("MemoryBarrier(SequentiallyConsistent)", "MemoryBarrier(Relaxed)"), "Atomic001"),
        (PROGRAM.replace("AtomicLoad(base, Acquire)", "AtomicLoad(PointerTo(base, Float32), Acquire) As Int32"), "Atomic002"),
        ("Function Main(): Int32 { Var area = Buffer(1); Var p = Unsafe(BufferAddress(area)); "
         "Return AtomicExchange(p, 1); }", "Unsafe001"),
    )
    for invalid, diagnostic in checks:
        source.write_text(invalid, encoding="ascii")
        for tool in (compiler, interpreter):
            result = subprocess.run([tool, source, "--Verify"], capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and diagnostic in result.stderr, result.stderr

    source.write_text(PROGRAM.replace("Offset(base, ISize(16)), UInt64", "Offset(base, ISize(17)), UInt64"),
                      encoding="ascii")
    subprocess.run([compiler, source, output], check=True, timeout=45)
    result = subprocess.run([output], capture_output=True, text=True, timeout=30)
    assert result.returncode != 42 and "atomicAlignment" in result.stderr, result.stderr

    source.write_text("""Permit Hardware;
Function Probe(): Int32 {
    Var data = Buffer(1);
    Unsafe {
        Var address = BufferAddress(data);
        AtomicStore(address, 42, Release);
        Return AtomicLoad(address, Acquire);
    }
}
Async Function Fetch(): Int32 => Probe();
Function Main(): Int32 => Await(Fetch());
""", encoding="ascii")
    subprocess.run([compiler, source, output], check=True, timeout=45)
    assert subprocess.run([output], timeout=30).returncode == 42
    unsynchronized = source.read_text(encoding="ascii").replace("AtomicLoad(address, Acquire)", "Load(address)")
    source.write_text(unsynchronized, encoding="ascii")
    result = subprocess.run([compiler, source, "--Verify"], capture_output=True, text=True, timeout=30)
    assert result.returncode == 1 and "Async009" in result.stderr, result.stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Atomic operation, ordering, and concurrency checks passed.")
