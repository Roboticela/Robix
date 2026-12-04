"""Exercise numeric lexing, contextual typing and range checks through public tools."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    work.mkdir()
    source = work / "Numbers.rx"
    compiler, interpreter = (build / (name + EXT) for name in ("Robixc", "Robix"))

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    source.write_text('''Const COUNT = 0b1_010 + 0o10 + 0x10 + 0_008;
Const HIGHEST = UInt64(0xffff_ffff_ffff_fffe) + UInt64(1);
Const FLOATING = 1.2_5E+1;
Function Byte(value: UInt8): UInt8 { Return value; }
Function Lower(): Int64 { Return -0x8000_0000_0000_0000; }
Function Fraction(): Float32 { Return -1.25e-1; }
Function Main(): Int32 {
    Var maximum: UInt64 = 18_446_744_073_709_551_615;
    Var tiny: Float32 = 1e-45;
    Var quiet = Float32(NaN);
    If (maximum != HIGHEST) { Return 1; }
    If (Lower() != Int64(-9223372036854775808)) { Return 2; }
    If (Byte(0xFF) != UInt8(255)) { Return 3; }
    If (Fraction() != Float32(-0.125)) { Return 4; }
    If (FLOATING != Float64(12.5)) { Return 5; }
    If (tiny == Float32(0.0)) { Return 6; }
    If (quiet == quiet) { Return 7; }
    If (Float64(Infinity) == Float64(-Infinity)) { Return 8; }
    Return COUNT;
}
''', encoding="ascii")
    program = work / ("Native" + EXT)
    run(compiler, source, program)
    run(program, status=42)
    run(interpreter, source, status=42)

    source.write_text("00_028 0B11 0xFE 0o17 3e+8 -2E-2 1.2_5 4. .5", encoding="ascii")
    tokens = [row for row in map(json.loads, run(build / ("Seed" + EXT), "--Tokens", source).stdout.splitlines())
              if row["Kind"] != "Whitespace"]
    assert [row["Text"] for row in tokens] == ["00_028", "0B11", "0xFE", "0o17", "3e+8", "-", "2E-2", "1.2_5", "4", ".", ".", "5", ""]
    assert [row["Kind"] for row in tokens[4:8]] == ["FloatingPointLiteral", "Operator", "FloatingPointLiteral", "FloatingPointLiteral"]

    for expression in ("0x", "0b102", "0o8", "0x_1", "1_", "1__2", "1_.2", "1._2", "1e+", "1e_2", "1e2_", "0x1.2p3"):
        source.write_text(f"Function Main(): Int32 {{ Return {expression}; }}", encoding="ascii")
        assert b"Syntax003" in run(compiler, source, "--Verify", status=1).stderr, expression
    for declaration, code in (
        ("Var value: UInt8 = 256;", b"Numeric001"), ("Var value: UInt8 = -1;", b"Numeric001"),
        ("Var value = 2147483648;", b"Numeric001"), ("Var value = UInt64(18446744073709551616);", b"Numeric001"),
        ("Var value: Float32 = 1e39;", b"Numeric002"), ("Var value = 1e+400;", b"Numeric002"),
        ("Var value: Float32 = 1e-50;", b"Numeric003"), ("Var value = 1e-400;", b"Numeric003"),
    ):
        source.write_text(f"Function Main(): Int32 {{ {declaration} Return 0; }}", encoding="ascii")
        assert code in run(compiler, source, "--Verify", "--Json", status=1).stderr, declaration
    source.write_text("Const BIG = UInt64(0xffffffffffffffff) + UInt64(1); Function Main(): Int32 { Return 0; }",
                      encoding="ascii")
    assert b"UInt64 arithmetic overflow" in run(compiler, source, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.09 numeric literal grammar and range checks passed")
