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

    for text, diagnostic in (
        ("Class Item { Constructor() { Return This(); } }", "Lifecycle001"),
        ("Class Item { Constructor() { Return Base(), Fields(); } }", "Lifecycle001"),
        ("Class Item { Constructor() { Return Fields(); } Constructor() { Return Fields(); } }", "Lifecycle001"),
        ("Class Item { Var value: Int32; Constructor() { Return Fields(); } }", "expected"),
        ("Class Item { Destructor() { Return; } } Function Main(): Int32 { "
         "Var original = Item(); Var owner = Move(original); Return SameObject(original, owner) As Int32; }", "requires an explicit ownership operation"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.25 constructor overloads, delegation, and initialization passed")
