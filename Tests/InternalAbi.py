"""Verify version metadata and LLVM's rejection of conflicting Robix IR modules."""
import os
from pathlib import Path
import re
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    compiler = build / ("Seed.exe" if os.name == "nt" else "Seed")
    modules = []
    for name, flags in (("First", ()), ("Second", ("--DebugInfo",))):
        source = work / f"{name}.rx"
        source.write_text(f"Function {name}(value: Int32): Int32 {{ Return value; }}", encoding="ascii")
        module = work / f"{name}.ll"
        subprocess.run([compiler, "--Library", *flags, source, module], check=True, timeout=60)
        assert re.search(r'!\{i32 1, !"Robix Internal ABI", i32 3\}', module.read_text(encoding="ascii"))
        modules.append(module)

    source = work / "Passing.rx"
    source.write_text("""Struct Pair { Var first: Int32; Var second: Bool; }
Function Identity(value: Pair): Pair { Return value; }
Function TestByte(value: Byte): Byte { Return value; }
Function TestBoolean(value: Bool): Bool { Return value; }
Function TestFloat(value: Float64): Float64 { Return value; }
Function TestAddress(value: Ptr): Ptr { Return value; }
Function TestVoid(value: Int32): Void { Return; }
Class Item { Property Number: Int32; }
Function ReadItem(value: Ref<Item>): Int32 { Var item = ReadRef(value); Return item.Number; }
Function Take(value: Owned<Int32>): Int32 { Return ReadCell(value); }
Function Read(value: Ref<Int32>): Int32 { Return ReadRef(value); }
Function Set(value: MutRef<Int32>): Void { WriteRef(value, 42); Return; }
Enum Failure { Unavailable }
Function Checked(value: Int32): Pair Throws Failure {
    If (value < 0) { Throw Failure.Unavailable; }
    Return Pair(value, True);
}
Function CheckOnly(value: Int32): Void Throws Failure {
    If (value < 0) { Throw Failure.Unavailable; }
    Return;
}
Function ForwardFailure(): Void Throws Failure { CheckOnly(-1); Return; }
""", encoding="ascii")
    lowered = work / "Passing.ll"
    subprocess.run([compiler, "--Library", source, lowered], check=True, timeout=60)
    ir = lowered.read_text(encoding="ascii")
    for function, argument, returns in (
        ("Identity", "%class.Pair", "%class.Pair"),
        ("TestByte", "i8", "i8"),
        ("TestBoolean", "i1", "i1"),
        ("TestFloat", "double", "double"),
        ("TestAddress", "ptr", "ptr"),
        ("TestVoid", "i32", "void"),
        ("ReadItem", "ptr", "i32"),
        ("Take", "ptr", "i32"),
        ("Read", "ptr", "i32"),
        ("Set", "ptr", "void"),
    ):
        signature = f"define {returns} @Robix.{function}({argument} %arg.value)"
        assert signature in ir, signature
        assert f"ret {returns}" in ir.split(signature, 1)[1].split("}", 1)[0], signature
    assert ("define i1 @Robix.Checked(i32 %arg.value, ptr nonnull %exception.result, ptr nonnull %exception.error)"
            in ir)
    assert "define i1 @Robix.CheckOnly(i32 %arg.value, ptr nonnull %exception.error)" in ir
    assert re.search(r"store %class\.Pair [^\n]+, ptr %exception\.result", ir)

    linked = work / "Compatible.bc"
    subprocess.run(["llvm-link", *modules, "-o", linked], check=True, timeout=30)
    incompatible = modules[1].read_text(encoding="ascii").replace('!"Robix Internal ABI", i32 3',
                                                                  '!"Robix Internal ABI", i32 2')
    modules[1].write_text(incompatible, encoding="ascii")
    result = subprocess.run(["llvm-link", *modules, "-o", linked], capture_output=True, text=True, timeout=30)
    assert result.returncode != 0 and "Robix Internal ABI" in result.stderr, result.stderr

    source.write_text(source.read_text(encoding="ascii") + """Function Main(): Int32 {
    Var item = Item(0);
    If (ReadItem(Ref(item)) != 0) { Return 2; }
    Mut Var value = 0;
    Set(MutRef(value));
    Var owner = Own(Read(Ref(value)));
    Var consumed = Take(Move(owner));
    Mut Var caught = False;
    Try { ForwardFailure(); } Catch (issue: Failure) { caught = issue == Failure.Unavailable; }
    If (!caught) { Return 4; }
    Try {
        Var result = Identity(Checked(consumed));
        If (result.second) { Return result.first; }
    } Catch (issue: Failure) { Return 3; }
    Return 1;
}
""", encoding="ascii")
    suffix = ".exe" if os.name == "nt" else ""
    driver, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    native = work / ("Passing" + suffix)
    subprocess.run([driver, source, native], check=True, timeout=60)
    assert subprocess.run([native], timeout=30).returncode == 42
    assert subprocess.run([interpreter, source], timeout=60).returncode == 42


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Internal ABI versions match in compatible LLVM modules and conflict on mismatched versions.")
