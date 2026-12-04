"""Exercise primitive layouts, bounds, borrowed text, and nonreturning functions."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    extension = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + extension) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"

    def run(tool, *flags, status=0, diagnostic=None):
        process = subprocess.run([tool, source, *flags], capture_output=True, text=True, timeout=30)
        assert process.returncode == status, (process.args, process.stdout, process.stderr)
        if diagnostic:
            assert diagnostic in process.stderr, process.stderr

    source.write_text("""Import Robix.Core;
Const LOWEST: Int = Int.Min;
Const HIGHEST: UInt = UInt.Max;
Function Echo(view: StringView): StringView { Return view; }
Function Stop(): Never { Panic; }
Function Chain(): Never { Stop(); }
Function Main(): Int32 {
    Var view = Echo(StringView(String("text")));
    Var minimum: Int8 = Int8.Min;
    Var maximum: UInt64 = UInt64.Max;
    Var zero: UInt16 = UInt16.Min;
    If (LOWEST != Int32(-2147483648)) { Return 1; }
    If (HIGHEST != UInt32(4294967295)) { Return 2; }
    If (minimum != Int8(-128)) { Return 3; }
    If (maximum != UInt64(18446744073709551615)) { Return 4; }
    If (zero.IsZero() == False) { Return 5; }
    If (SizeOf(Int64) != USize(8)) { Return 6; }
    If (SizeOf(Char) != USize(4)) { Return 7; }
    If (AlignOf(ISize) != AlignOf(Ptr)) { Return 8; }
    If (SizeOf(ISize) != SizeOf(Ptr)) { Return 9; }
    Var byte: Byte = Byte.Max;
    If (SizeOf(Byte) != USize(1) || byte != UInt8.Max) { Return 10; }
    If (SizeOf(Bool) != USize(1) || AlignOf(Bool) != USize(1)) { Return 11; }
    If (!Robix.Core.Values.Logic.FromByte(byte) || Robix.Core.Values.Logic.FromByte(Byte(0))) { Return 12; }
    If (Robix.Core.Values.Logic.ToByte(True) != UInt8(1) || Robix.Core.Values.Logic.ToByte(False) != UInt8(0)) { Return 13; }
    Return 42;
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    for text, diagnostic in (
        ("Function Invalid(): Never { Return; }", "Type004"),
        ("Function Invalid(): Never {}", "Type004"),
        ("Function Invalid(value: Never): Void { Return; }", "Type004"),
        ("Function NeverValue(): Never { Panic; } Function Main(): Int32 { Return NeverValue(); }", "statement position"),
        ("Function Main(): Int32 { Var value: Void = 1; Return 0; }", "Void is only a return type"),
        ("Type Unsupported = Float16;", "Type001"),
        ("Type Unsupported = Int128;", "Type001"),
        ("Type Unsupported = UInt128;", "Type001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.15 primitive type semantics passed")
