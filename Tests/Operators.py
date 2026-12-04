"""Check precedence, checked arithmetic, shifts, comparisons, and conversions."""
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

    source.write_text("""Const WEIGHT = 2 + 3 * 4;
Const QUOTIENT = -17 / 5;
Const REMAINDER = -17 % 5;
Const BIGGEST_REMAINDER = Int64.Min % Int64(-1);
Const WRAPPED = WrappingAdd(UInt8(255), UInt8(1));
Const SATURATED = SaturatingMultiply(Int8(-64), Int8(4));
Const SIGNED_SHIFT = -32 >> 2;
Const UNSIGNED_SHIFT = UInt32(16) << UInt32(2);
Const FLOATING = Float32(3.0) / Float32(2.0);
Function Divide(left: Int32, right: Int32): Int32 { Return left / right; }
Function Shift(value: UInt32, count: UInt32): UInt32 { Return value >> count; }
Function Narrow(value: Int32): UInt8 { Return value As UInt8; }
Function TrapPointer(): Ptr { Panic; }
Function Main(): Int32 {
    Var data = Some("text") ?? Null ?? TrapPointer();
    If (WEIGHT != 14 || QUOTIENT != -3 || REMAINDER != -2) { Return 1; }
    If (BIGGEST_REMAINDER != Int64(0) || WRAPPED != UInt8(0) || SATURATED != Int8(-128)) { Return 2; }
    If (SIGNED_SHIFT != -8 || UNSIGNED_SHIFT != UInt32(64)) { Return 3; }
    If (FLOATING != Float32(1.5) || Float64(NaN) < 0.0) { Return 4; }
    If (Shift(UInt32(128), UInt32(2)) != UInt32(32)) { Return 5; }
    If (Narrow(255) != UInt8(255)) { Return 6; }
    If (False || True && False) { Return 7; }
    If ((1 | 2 & 4) != 1) { Return 8; }
    Let value = Divide(84, 2);
    If (value Is Int32) { Return value; }
    Return 0;
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for expression, diagnostic in (
        ("1 < 2 < 3", "Chained comparisons"),
        ("True == 1 < 3", "Chained comparisons"),
        ("1 / 0", "Numeric004"),
        ("Int32.Min / -1", "Numeric004"),
        ("1 << 32", "Numeric005"),
        ("1 >> -1", "Numeric005"),
        ("1 >>= 1", "Expression001"),
        ("256 As UInt8", "Conversion001"),
        ("Int32(1) + UInt32(1)", "invalid operands"),
    ):
        source.write_text(f"Function Main(): Int32 {{ Var answer = {expression}; Return 0; }}", encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Sections 2.17 and 2.18 operator precedence and numeric semantics passed")
