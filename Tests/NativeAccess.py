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

    archive_source = work / "Answer.c"
    archive_source.write_text("#include <stdlib.h>\nint rx_Answer(void) { return 42; }\n"
                              "int vendor_answer(void) { return 42; }\nvoid vendor_consume(void *value) { free(value); }\n"
                              "_Bool vendor_invert(_Bool value) { return !value; }\n",
                              encoding="ascii")
    archive_object = work / "Answer.o"
    archive = work / ("Answer.lib" if os.name == "nt" else "libAnswer.a")
    run("clang", "-c", archive_source, "-o", archive_object)
    run("llvm-ar", "rcs", archive, archive_object)
    source.write_text(f'@NativeLibrary("{archive.name}") @ExternalName("vendor_invert") '
                      'Extern Function Invert(value: Bool): Bool; '
                      'Function Main(): Int32 { Unsafe { If (Invert(True) || !Invert(False)) { Return 1; } } Return 42; }',
                      encoding="ascii")
    lowered = work / "Bool.ll"
    run(compiler, source, lowered, "--Emit", "IR")
    ir = lowered.read_text(encoding="ascii")
    if platform.machine().lower() in {"amd64", "x86_64"}:
        assert "declare zeroext i1 @vendor_invert(i1 zeroext" in ir
        assert "call zeroext i1 @vendor_invert(i1 zeroext" in ir
    else:
        assert "declare i1 @vendor_invert(i1 " in ir
        assert "call i1 @vendor_invert(i1 " in ir
    run(interpreter, source, "--Verify")
    run(compiler, source, output)
    run(output, status=42)
    declaration = f'@NativeLibrary("{archive.name}") Extern Function Answer(): Int32;'
    source.write_text(declaration + " Function Main(): Int32 => Unsafe(Answer());", encoding="ascii")
    run(interpreter, source, "--Verify")
    assert "compiled execution" in run(interpreter, source, status=1).stderr
    run(compiler, source, output)
    run(output, status=42)
    source.write_text('@ExternalName("vendor_answer") ' + declaration +
                      " Function Main(): Int32 => Unsafe(Answer());", encoding="ascii")
    run(interpreter, source, "--Verify")
    run(compiler, source, output)
    run(output, status=42)
    source.write_text('@CallingConvention(Cdecl) @ExternalName("vendor_answer") ' + declaration +
                      " Function Main(): Int32 => Unsafe(Answer());", encoding="ascii")
    run(compiler, source, output)
    run(output, status=42)
    if platform.machine().lower() in {"amd64", "x86_64"}:
        source.write_text("@CallingConvention(Win64) Extern Function Answer(): Int32; "
                          "Function Main(): Int32 => Unsafe(Answer());", encoding="ascii")
        lowered = work / "Convention.ll"
        run(compiler, source, lowered, "--Emit", "IR")
        assert "call win64cc i32 @rx_Answer" in lowered.read_text(encoding="ascii")
    for invalid in ("@CallingConvention(Unknown) Extern Function Answer(): Int32;",
                    "@CallingConvention(Cdecl) Extern Cdecl Function Answer(): Int32;"):
        source.write_text(invalid + " Function Main(): Int32 => 0;", encoding="ascii")
        for tool in (compiler, interpreter):
            assert "Native003" in run(tool, source, "--Verify", status=1).stderr
    source.write_text('@ExternalName("vendor_answer") Extern Function First(): Int32; '
                      '@ExternalName("vendor_answer") Extern Function Second(): Int32; '
                      'Function Main(): Int32 => 0;', encoding="ascii")
    assert "Native002" in run(compiler, source, "--Verify", status=1).stderr
    source.write_text(declaration.replace(archive.name, "../" + archive.name) +
                      " Function Main(): Int32 => 0;", encoding="ascii")
    for tool in (compiler, interpreter):
        assert "Native001" in run(tool, source, "--Verify", status=1).stderr

    transfer = (f'@NativeLibrary("{archive.name}") @ExternalName("vendor_consume") '
                'Unsafe Extern Function Consume(address: Ptr): Void; '
                'ForeignContract Consume = TakesOwnership; '
                'Function Main(): Int32 { Var owner = Own(42); TransferToNative(Consume, Move(owner)); Return 42; }')
    source.write_text(transfer, encoding="ascii")
    run(interpreter, source, "--Verify")
    run(compiler, source, output)
    run(output, status=42)
    for changed, diagnostic in ((transfer.replace("Return 42;", "Return ReadCell(owner);"), "Ownership001"),
                                (transfer.replace("TransferToNative(Consume, Move(owner))", "Unsafe(Consume(Unsafe(Address(owner))))"), "Native004"),
                                (transfer.replace("TakesOwnership", "CallerSynchronized"), "Native004")):
        source.write_text(changed, encoding="ascii")
        for tool in (compiler, interpreter):
            assert diagnostic in run(tool, source, "--Verify", status=1).stderr

    if platform.machine().lower() in {"amd64", "x86_64"}:
        assembly = '''Permit Hardware;
Function Main(): Int32 {
    Unsafe { Asm { "nop"; } ("", NoMemory, NoOwnership); }
    Return Unsafe(Asm { "movl $1, $0"; "addl $$1, $0"; } ("=r,r,~{cc}", NoMemory, NoOwnership, 41));
}
'''
        source.write_text(assembly, encoding="ascii")
        run(interpreter, source, "--Verify")
        run(compiler, source, output)
        run(output, status=42)
        source.write_text(assembly.replace('Asm { "nop"; }', 'Asm {}'), encoding="ascii")
        assert "Assembly001" in run(compiler, source, "--Verify", status=1).stderr
        for instruction in ("ret", "jmp elsewhere", "nop; call elsewhere", ".byte 0xc3", "entry: nop"):
            source.write_text(assembly.replace('"nop"', f'"{instruction}"'), encoding="ascii")
            for tool in (compiler, interpreter):
                assert "Assembly002" in run(tool, source, "--Verify", status=1).stderr
        only = '''Permit Hardware;
Asm Function AddOne(value: Int32): Int32
    Asm { "movl $1, $0"; "addl $$1, $0"; } ("=r,r,~{cc}", NoMemory, NoOwnership, value);
Asm Function Pause(): Void Asm { "nop"; } ("", NoMemory, NoOwnership);
Function Main(): Int32 {
    Unsafe(Pause());
    Return Unsafe(AddOne(41));
}
'''
        source.write_text(only, encoding="ascii")
        run(interpreter, source, "--Verify")
        run(compiler, source, output)
        run(output, status=42)
        source.write_text(only.replace("Unsafe(AddOne(41))", "AddOne(41)"), encoding="ascii")
        assert "Unsafe001" in run(compiler, source, "--Verify", status=1).stderr
        for modifier in ("@Naked", "[CustomPrologue]"):
            source.write_text(only.replace("Asm Function AddOne", modifier + " Asm Function AddOne"), encoding="ascii")
            for tool in (compiler, interpreter):
                assert "Assembly004" in run(tool, source, "--Verify", status=1).stderr
        source.write_text(only.replace('"nop"', '"movl $$0, %esp"'), encoding="ascii")
        assert "compiler-managed stack" in run(compiler, source, "--Verify", status=1).stderr
        source.write_text(only.replace('("", NoMemory', '("~{rbp}", NoMemory'), encoding="ascii")
        assert "compiler-managed stack" in run(compiler, source, "--Verify", status=1).stderr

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
        source.write_text(address_space.replace("Return Load(Require(optional));", "Return DeviceLoad(Require(optional));"),
                          encoding="ascii")
        assert "Pointer003" in run(compiler, source, "--Verify", status=1).stderr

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

    source.write_text('''Function MoveBy(distance: ISize): Int32 {
    Var storage = Buffer(2);
    Unsafe {
        Var base = BufferAddress(storage);
        Var limit = Offset(base, ISize(8));
        If (SameAddress(limit, base)) { Return 1; }
        Var last = PointerTo(Offset(limit, distance), Int32);
        Store(last, 42);
        Return Load(last);
    }
}
Function Main(): Int32 { Return MoveBy(ISize(-4)); }
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    dma = work / "Dma.c"
    dma.write_text("""#include <stddef.h>
_Bool transfer(void *storage, size_t bytes, int direction) {
    return storage != NULL && bytes == 4 && direction == 3;
}
""", encoding="ascii")
    dma_object = work / ("Dma.obj" if os.name == "nt" else "Dma.o")
    dma_library = work / ("Dma.lib" if os.name == "nt" else "libDma.a")
    run("clang", "-c", dma, "-o", dma_object)
    run("llvm-ar", "rcs", dma_library, dma_object)
    source.write_text(f'''Permit Hardware;
@NativeLibrary("{dma_library.name}") @ExternalName("transfer")
Unsafe Extern Function Transfer(storage: Ptr, bytes: USize, direction: Int32): Bool;
DmaContract TransferBoth = Transfer, Bidirectional;
Function Main(): Int32 {{
    Var buffer = PinnedBuffer(1);
    Unsafe {{ If (DmaTransfer(TransferBoth, buffer)) {{ Return 42; }} }}
    Return 1;
}}
''', encoding="ascii")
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

    source.write_text('''Permit Hardware;
Function Restore(bits: USize): Ptr { Return Unsafe(AddressFrom(bits)); }
Function Main(): Int32 {
    Var storage = Buffer(2);
    Unsafe {
        Var address = Offset(BufferAddress(storage), ISize(4));
        DeviceStore(address, 42);
        Var bits = AddressOf(address);
        Var empty: Ptr? = Null;
        If (empty == Null && bits != USize(0)) { Return DeviceLoad(Restore(bits)); }
    }
    Return 1;
}
''', encoding="ascii")
    ir_file = work / "Address.ll"
    run(compiler, source, ir_file, "--Emit", "IR")
    ir = ir_file.read_text(encoding="ascii")
    assert "getelementptr i8, ptr" in ir and "ptrtoint ptr" in ir and "to i64" in ir
    assert "inttoptr i64" in ir and "icmp eq i64" in ir
    run(compiler, source, output)
    run(output, status=42)

    source.write_text('''Function Main(): Int32 {
    [Align(8)] Var storage = Buffer(2);
    Unsafe {
        Var aligned = PointerTo(BufferAddress(storage), UInt32);
        Var unaligned = PointerTo(Offset(BufferAddress(storage), ISize(5)), UInt16);
        StoreAligned(aligned, UInt32(19));
        StoreUnaligned(unaligned, UInt16(23));
        Return (LoadAligned(aligned) As Int32) + (LoadUnaligned(unaligned) As Int32);
    }
}
''', encoding="ascii")
    run(compiler, source, ir_file, "--Emit", "IR")
    ir = ir_file.read_text(encoding="ascii")
    assert any("load volatile i32" in line and "align 4" in line for line in ir.splitlines())
    assert any("load volatile i16" in line and "align 1" in line for line in ir.splitlines())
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
        ("Function Main(): Int32 { Var buffer = Buffer(1); Unsafe { Var p = BufferAddress(buffer); "
         "Store(p, 1); } Return Unsafe(Load(p)); }", "unknown value"),
        ("Function Main(): Int32 { Var buffer = Buffer(1); Var p = Unsafe(BufferAddress(buffer)); "
         "Unsafe { Store(p, 1); } Return Load(p); }", "Unsafe001"),
        ("Function Main(): Int32 { Var buffer = Buffer(1); Var p = Unsafe(BufferAddress(buffer)); "
         "Return LoadAligned(p); }", "Unsafe001"),
        ("Function Main(): Int32 { Unsafe { Var owner = Own(1); Var borrow = BorrowCell(owner); "
         "WriteCell(owner, 2); Return ReadRef(borrow); } }", "Borrow001"),
        ("Unsafe Extern Function Native(value: Int32): Int32; Function Main(): Int32 { Unsafe { "
         "Var fn = Function(value: Int32): Int32 => Native(value); Return fn(42); } }", "requires Unsafe"),
        ("Function Main(): Int32 { Unsafe { Var address = AddressFrom(USize(1)); Return 0; } }", "requires Permit Hardware"),
        ("Permit Hardware; Function Main(): Int32 { Unsafe { Var address = AddressFrom(USize(0)); "
         "Return 0; } }", "Pointer002"),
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
        ("Function Main(): Int32 { Var storage = Buffer(1); Unsafe { "
         "Return Load(Offset(BufferAddress(storage), ISize(4))); } }", "Pointer004"),
        ("Function Main(): Int32 { Var storage = Buffer(1); Unsafe { "
         "Var pointer = Offset(BufferAddress(storage), ISize(-1)); Return 0; } }", "Pointer004"),
        ("Function Main(): Int32 { Var owner = Allocate(42); Var pointer = Unsafe(Address(owner)); "
         "Release(owner); Return Unsafe(Load(pointer)); }", "Pointer004"),
        ("Function Main(): Int32 { Var storage = Buffer(2); Unsafe { Var a = PointerTo(BufferAddress(storage), Int32); "
         "Var b = Offset(a, ISize(4)); If (a < b) { Return 0; } Return 1; } }", "Pointer001"),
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
