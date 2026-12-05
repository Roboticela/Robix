"""Check constructor selection, delegation, and initialization of base fields."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    extension = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + extension) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"

    def run(tool, *args, status=0, diagnostic=None):
        result = subprocess.run([tool, source, *args], capture_output=True, text=True, timeout=30)
        assert result.returncode == status, (result.args, result.returncode, result.stderr)
        if diagnostic:
            assert diagnostic in result.stderr, result.stderr

    source.write_text("""Class BaseItem {
    Var number: Int32;
    Constructor(value: Int32) { Return Fields(value + 1); }
    Function Read(): Int32 { Return number; }
}
Class Derived: BaseItem {
    Property Extra: Int32;
    Constructor(value: Int32, extra: Int32) { Return Base(value), Fields(extra); }
    Constructor(value: Int32) { Return This(value, 2); }
    Constructor(value: Bool) { Return This(40, 1); }
}
Class Guard {
    Private Var number: Int32;
    Constructor(value: Int32) { Return Fields(value); }
    Destructor() { Return; }
    Function Read(): Int32 { Return number; }
}
Class BaseGuard {
    Private Var address: Ptr;
    Constructor(target: Ptr) { Return Fields(target); }
    Destructor() {
        Unsafe(Store(address, Unsafe(Load(address)) * 10 + 2));
        Return;
    }
}
Class DerivedGuard: BaseGuard {
    Private Var target: Ptr;
    Constructor(destination: Ptr) { Return Base(destination), Fields(destination); }
    Destructor() {
        Unsafe(Store(target, Unsafe(Load(target)) * 10 + 4));
        Return;
    }
}
Function Main(): Int32 {
    Var first = Derived(39);
    Var second = Derived(True);
    If (first.Read() + first.Extra != 42) { Return 1; }
    Var original = Guard(second.Read() + second.Extra);
    Var owner = Move(original);
    If (owner.Read() != 42) { Return 2; }
    Var buffer = Buffer(1);
    { Var derived = DerivedGuard(Unsafe(BufferAddress(buffer))); }
    Return BufferRead(buffer, 0);
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    lowered = work / "Lifecycle.ll"
    run(compiler, lowered, "--Emit", "IR")
    ir = lowered.read_text(encoding="ascii").replace('"', '')
    assert "define internal void @DerivedGuard.$unwind(ptr nonnull %saved)" in ir
    assert "call void @DerivedGuard.$destructor(%class.DerivedGuard %object)" in ir
    destructor = ir.split("define internal void @DerivedGuard.$destructor(", 1)[1].split("\n}", 1)[0]
    assert destructor.index("@DerivedGuard.$destructor.body") < destructor.index("call void @BaseGuard.$destructor")

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Resources.{Defer};
Function Append(address: Ptr, digit: Int32): Void {
    Unsafe(Store(address, Unsafe(Load(address)) * 10 + digit));
    Return;
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    Var address = Unsafe(BufferAddress(storage));
    {
        Mut Var digit = 2;
        Defer Append(address, digit);
        digit = 4;
        Defer { Append(address, digit); }
        digit = 9;
        If (False) { Defer Append(address, 9); }
        If (BufferRead(storage, 0) != 0) { Return 1; }
    }
    Return BufferRead(storage, 0);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Resources.{Using};
Import Syntax Robix.Language.Exceptions.{Try, Catch, Throw};
Import Syntax Robix.Language.DataTypes.{Enum};
Enum Failure { Broken }
Class Meter {
    Private Var target: Ptr;
    Constructor(address: Ptr) { Return Fields(address); }
    Destructor() { Unsafe(Store(target, Unsafe(Load(target)) + 1)); Return; }
}
Function Early(address: Ptr): Void {
    Using Var meter = Meter(address);
    Return;
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    BufferWrite(storage, 0, 37);
    Var address = Unsafe(BufferAddress(storage));
    Using (Var meter = Meter(address)) {}
    Early(address);
    Mut Var counter = 0;
    While (True) {
        Using (Var meter = Meter(address)) {
            counter += 1;
            If (counter == 1) { Continue; }
            Break;
        }
    }
    Try { Using (Var meter = Meter(address)) { Throw Failure.Broken; } }
    Catch (failure: Failure) {}
    Return BufferRead(storage, 0);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Resources.{Defer};
Function Main(): Int32 {
    Mut Var iteration = 0;
    While (iteration < 40000) {
        Var owner = Allocate(41);
        Defer Release(owner);
        WriteCell(owner, ReadCell(owner) + 1);
        If (ReadCell(owner) != 42) { Return 1; }
        iteration += 1;
    }
    Return 42;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Resources.{Defer};
Function Append(address: Ptr, digit: Int32): Void {
    Unsafe(Store(address, Unsafe(Load(address)) * 10 + digit));
    Return;
}
Class Guard {
    Private Var target: Ptr;
    Constructor(address: Ptr) { Return Fields(address); }
    Destructor() { Append(target, 4); Return; }
}
Function Finish(address: Ptr): Void {
    Defer Append(address, 2);
    Var guard = Guard(address);
    Defer {
        While (True) { Append(address, 0); Break; }
    }
    Return;
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    Var address = Unsafe(BufferAddress(storage));
    Finish(address);
    Return BufferRead(storage, 0);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    program = '''Import Robix.Core.{Disposable};
Function Check(address: Ptr): Void {
    If (Unsafe(Load(address)) != 42) { Panic; }
    Return;
}
Struct Handle: Disposable {
    Var address: Ptr;
    Var succeeds: Bool;
    Function Dispose(): Bool {
        Unsafe(Store(address, 42));
        Return succeeds;
    }
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    Var address = Unsafe(BufferAddress(storage));
    {
        Var handle = Handle(address, True);
        Defer Check(address);
        Defer Dispose(handle);
    }
    Return BufferRead(storage, 0);
}
'''
    source.write_text(program, encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    source.write_text(program.replace("Handle(address, True)", "Handle(address, False)"), encoding="ascii")
    run(interpreter, "--Json", status=1, diagnostic="DisposeFailed")
    run(compiler, output)
    failed = subprocess.run([output], capture_output=True, text=True, timeout=30)
    assert failed.returncode != 0 and "DisposeFailed" in failed.stderr, failed.stderr

    for text, diagnostic in (
        ("Class Item { Constructor() { Return This(); } }", "Lifecycle001"),
        ("Class Item { Constructor() { Return Base(), Fields(); } }", "Lifecycle001"),
        ("Class Item { Constructor() { Return Fields(); } Constructor() { Return Fields(); } }", "Lifecycle001"),
        ("Class Item { Var value: Int32; Constructor() { Return Fields(); } }", "expected"),
        ("Class Item { Destructor() { Return; } } Function Main(): Int32 { "
         "Var original = Item(); Var owner = Move(original); Return SameObject(original, owner) As Int32; }", "requires an explicit ownership operation"),
        ("Function Main(): Int32 { Using (Var owner = Allocate(42)) {} Return 0; }", "Ownership003"),
        ("Function Main(): Int32 { Using (Var owner = Own(42)) { Var duplicate = Move(owner); } Return 0; }", "Ownership003"),
        ("Function Main(): Int32 { Using Var owner = Own(42); Var duplicate = Move(owner); Return 0; }", "Ownership003"),
        ("Function Main(): Int32 { Using Var owner = Allocate(42); Return 0; }", "Ownership003"),
        ("Function Main(): Int32 { Defer 42; Return 0; }", "Cleanup003"),
        ("Function Main(): Int32 { Var value = 42; Defer Dispose(value); Return 0; }", "Cleanup004"),
        ("Function Main(): Int32 { Defer { Return; } Return 0; }", "Cleanup001"),
        ("Function Main(): Int32 { While (True) { Defer { Break; } } Return 0; }", "Cleanup001"),
        ("Enum Failure { Broken } Function Main(): Int32 { Defer { Throw Failure.Broken; } Return 0; }", "Cleanup001"),
        ("Function Main(): Int32 { Defer { Rethrow; } Return 0; }", "Cleanup001"),
        ("Function Main(): Int32 { Defer { Terminate(1); } Return 0; }", "Cleanup001"),
        ("Function Main(): Int32 { Var owner = Own(1); Defer Release(owner); Return 0; }", "Cleanup004"),
        ("Function Main(): Int32 { Var owner = Allocate(1); Defer Release(owner); Release(owner); Return 0; }", "Cleanup005"),
        ("Function Main(): Int32 { Var owner = Allocate(1); Defer Release(owner); Defer Release(owner); Return 0; }", "Cleanup005"),
        ("Function Main(): Int32 { Var owner = Allocate(1); Defer Release(owner); Var moved = Adopt(owner); Return 0; }", "Cleanup005"),
        ("Function Main(): Int32 { Var owner = Allocate(1); Var loan = BorrowCell(owner); "
         "Defer Release(owner); Return ReadRef(loan); }", "Borrow001"),
        ("Function Main(): Int32 { Var cell = Own(1); Var loan = BorrowCell(cell); "
         "Defer { Var copied = ReadRef(loan); } Return 0; }", "Cleanup002"),
        ("Function Handle(): Void { Defer { Var cell = Own(1); } Panic; } "
         "MemoryEffect Handle = NoAllocation; Function Main(): Int32 => 0;", "NoAllocation contract violated"),
        ("LanguageProfile Kernel; Function Main(): Int32 { Using (Var owner = Own(42)) {} Return 0; }", "Syntax005"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Constructor, destructor, and resource cleanup checks passed")
