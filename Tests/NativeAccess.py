"""Check the lifetime of a lexical unsafe capability in both entry points."""
import os
from pathlib import Path
import platform
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Access.rx"
    output = work / ("Access" + suffix)

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=35)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    source.write_text("""Function Main(): Int32 {
    Unsafe {
        Var storage = Buffer(2);
        Var second = Offset(BufferAddress(storage), ISize(4));
        Store(second, 42);
        Unsafe { Return Load(second); }
    }
}
""", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    if platform.machine().lower() in {"amd64", "x86_64"}:
        address_space = '''Permit Hardware;
Function Main(): Int32 {
    Var storage = Buffer(2);
    Unsafe {
        Var base: Ptr<Int32, 1> = PointerTo(BufferAddress(storage), Int32, 1);
        Var second = Offset(base, ISize(4));
        Store(second, 42);
        Var optional: Ptr<Int32, 1>? = Some(second);
        Return Load(Require(optional));
    }
}
'''
        source.write_text(address_space, encoding="ascii")
        run(compiler, source, output)
        run(output, status=42)
        rejected = run(interpreter, source, status=1)
        assert "hardware" in rejected.stderr.lower(), rejected.stderr
        source.write_text(address_space.replace("Permit Hardware;", ""), encoding="ascii")
        assert "requires Permit Hardware" in run(compiler, source, "--Verify", status=1).stderr

    source.write_text('''Function Main(): Int32 {
    [Align(64)] Var storage = Buffer(1);
    [Align(32)] Mut Var value = 41;
    value += 1;
    Unsafe {
        Var bits = AddressOf(BufferAddress(storage));
        If (bits % USize(64) != USize(0)) { Return 1; }
        Return value;
    }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    source.write_text('''Unsafe Function ReadWord(address: Ptr<UInt16>): UInt16 => Load(address);
Unsafe Function SetWord(address: Ptr<UInt16>, value: UInt16): Void {
    Store(address, value);
    Return;
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    Var word = Unsafe(PointerTo(Unsafe(BufferAddress(storage)), UInt16));
    Unsafe(SetWord(word, 42));
    Return Unsafe(ReadWord(word)) As Int32;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    source.write_text('''Type Word = Ptr<UInt16>;
Function Read(address: Word): UInt16 { Return Unsafe(Load(address)); }
Function Main(): Int32 {
    Var storage = Buffer(1);
    Unsafe {
        Var low: Word = PointerTo(BufferAddress(storage), UInt16);
        Var high = Offset(low, ISize(2));
        Store(low, 19);
        Store(high, 23);
        Var optional: Ptr<UInt16>? = Some(high);
        Return (Read(low) + Load(Require(optional))) As Int32;
    }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    atomic = """Permit Hardware;
Function Main(): Int32 {
    Unsafe {
        Var buffer = Buffer(1, 4);
        Var address = BufferAddress(buffer);
        AtomicStore(address, 40, Release);
        Var previous = AtomicAdd(address, 2, AcquireRelease);
        MemoryBarrier(Acquire);
        If (previous != 40 || AtomicLoad(address, Relaxed) != 42) { Return 0; }
        Return AtomicLoad(address, Acquire);
    }
}
"""
    source.write_text(atomic, encoding="ascii")
    run(compiler, source, output)
    run(output, status=42)
    for wrong_order in (
        atomic.replace("AtomicLoad(address, Acquire)", "AtomicLoad(address, Release)"),
        atomic.replace("AtomicStore(address, 40, Release)", "AtomicStore(address, 40, Acquire)"),
        atomic.replace("MemoryBarrier(Acquire)", "MemoryBarrier(Relaxed)"),
    ):
        source.write_text(wrong_order, encoding="ascii")
        for tool in compiler, interpreter:
            assert "[Atomic001]" in run(tool, source, "--Verify", status=1).stderr

    for program, diagnostic in (
        ("Function Main(): Int32 { Var buffer = Buffer(1); Var p = Unsafe(BufferAddress(buffer)); "
         "Unsafe { Store(p, 1); } Return Load(p); }", "unknown value"),
        ("Function Main(): Int32 { Unsafe { Var owner = Own(1); Var borrow = BorrowCell(owner); "
         "WriteCell(owner, 2); Return ReadRef(borrow); } }", "Borrow001"),
        ("Unsafe Extern Function Native(value: Int32): Int32; Function Main(): Int32 { Unsafe { "
         "Var fn = Function(value: Int32): Int32 => Native(value); Return fn(42); } }", "requires Unsafe"),
        ("Function Main(): Int32 { Unsafe { Var address = AddressFrom(USize(1)); Return 0; } }", "requires Permit Hardware"),
        ("Function Main(): Int32 { Var b = Buffer(1); Var p = Unsafe(BufferAddress(b)); "
         "Var invalid = p + 1; Return 0; }", "Pointer001"),
        ("Function Main(): Int32 { Var b = Buffer(1); Var p = Unsafe(BufferAddress(b)); "
         "Var invalid = p - p; Return 0; }", "Pointer001"),
        ("Function Main(): Int32 { Var b = Buffer(1); Var p = Unsafe(BufferAddress(b)); "
         "Var invalid = Unsafe(Offset(p, UInt32(1))); Return 0; }", "Pointer001"),
        ("Function Main(): Int32 { Var invalid = Unsafe(Offset(Null, ISize(1))); Return 0; }", "Pointer001"),
        ("Function Main(): Int32 { Var b = Buffer(1); Unsafe { "
         "Var invalid: Ptr<Int32> = PointerTo(BufferAddress(b), UInt16); } Return 0; }", "Type001"),
        ("Function Main(): Int32 { Var b = Buffer(1); Unsafe { Var p = PointerTo(BufferAddress(b), UInt16); "
         "Store(p, True); } Return 0; }", "Type001"),
        ("Function Main(): Int32 { Var p: Ptr<Int32>? = Null; Return Unsafe(Load(p)); }", "Pointer002"),
        ("Unsafe Function Reveal(value: Int32): Int32 => value; "
         "Function Main(): Int32 { Return Reveal(42); }", "Unsafe001"),
        ("Unsafe Function Reveal(value: Int32): Int32 => value; "
         "Function Main(): Int32 { Unsafe { Var callable = Reveal; Return callable(42); } }", "Unsafe001"),
        ("Unsafe Function Main(): Int32 => 42;", "Unsafe001"),
        ("Forward Function Reveal(value: Int32): Int32; Function Read(): Int32 => Reveal(42); "
         "Unsafe Function Reveal(value: Int32): Int32 => value;", "Unsafe001"),
        ("Unsafe Function Reveal(value: Int32): Int32 => value; "
         "Overload Function Reveal(value: Bool): Int32 => 42;", "Overload requires"),
        ("Function Main(): Int32 { [Align(3)] Var buffer = Buffer(1); Return 0; }", "Layout001"),
        ("Function Main(): Int32 { [Align(16)] Var buffer = Buffer(1, 32); Return 0; }", "Layout001"),
        ("Function Main(): Int32 { [Align(16)] Var scalar = 42; Return scalar; }", "Layout001"),
        ("Type Pointer = Ptr<Int32, 2>; Function Main(): Int32 => 0;", "Pointer003"),
    ):
        source.write_text(program, encoding="ascii")
        for tool in compiler, interpreter:
            assert diagnostic in run(tool, source, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.35 unsafe block checks passed")
