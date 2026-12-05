"""Check value copying, explicit packed offsets, and struct constructors."""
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

    source.write_text("""Interface Readable { Function Read(): Int32; }
Packed Struct Item: Readable {
    Var tag: UInt8;
    Offset 5;
    Mut Var count: Int32;
    Constructor(value: Int32) { Return Fields(UInt8(1), value); }
    Function Read(): Int32 { Return count; }
}
Struct Wrapper { Var item: Item; }
Struct Empty {}
Struct Natural { Var tag: UInt8; Var number: Int32; }
Packed Struct Manual {
    Var prefix: UInt8;
    Var nested: Natural;
    Offset 12;
    Mut Var value: UInt16;
}
Function Read(value: Readable): Int32 => value.Read();
Function Main(): Int32 {
    Mut Var first = Item(40);
    Var second = Copy(first);
    first.count = 42;
    If (Read(second) != 40 || OffsetOf(Item, count) != USize(5)) { Return 1; }
    If (SizeOf(Item) != USize(9) || AlignOf(Item) != USize(1) || SizeOf(Empty) != USize(0)) { Return 2; }
    If (Wrapper(first) == Wrapper(second)) { Return 3; }
    Mut Var manual = Manual(UInt8(1), Natural(UInt8(2), 17), UInt16(23));
    manual.value += UInt16(1);
    If (OffsetOf(Manual, nested) != USize(1) || OffsetOf(Manual, value) != USize(12) ||
        SizeOf(Manual) != USize(14) || manual.nested.number != 17 || manual.value != UInt16(24)) { Return 4; }
    Return Read(first);
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    for text, code in (
        ("Packed Struct Bad { Var first: Int32; Offset 3; Var second: Int32; }", "Struct001"),
        ("Struct Bad { Offset 0; Var first: Int32; }", "Struct001"),
        ("Packed Struct Bad { Offset 4; Public Function Read(): Int32 => 1; }", "Struct001"),
        ("Packed Struct Bad { Offset 4; Static Var value = 42; }", "Struct001"),
        ("Struct Bad { Var nested: Bad; }", "Type001"),
        ("Struct Bad { Destructor() { Return; } }", "destructors require a concrete class"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.26 struct value copying and layouts passed")
