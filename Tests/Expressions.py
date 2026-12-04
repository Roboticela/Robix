"""Check expression lowering, array indexing, and lazy Boolean evaluation."""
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

    source.write_text("""Type Vector = Array<Int32, 2>;
Function At(values: Vector, index: Int32): Int32 { Return values[index]; }
Function Trip(): Bool { Panic; }
Function Increment(): Int32 { Return 1; }
Function Main(): Int32 {
    Var vec = Vector(1, 20);
    Var add = Function (value) => value + Increment();
    Var scale = Function (value: Int32): Int32 { Return value + value; };
    If (False && Trip()) { Return 1; }
    If (!(True || Trip())) { Return 2; }
    Mut Var result = -(-scale(At(vec, 1)));
    result += add(vec[0]);
    result ^= 0;
    Return +result;
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Function Main(): Int32 { Var data = Array<Int32, 1>(1); Return data[-1]; }", "Expression002"),
        ("Function Main(): Int32 { Var data = Array<Int32, 1>(1); Return data[1]; }", "Expression002"),
        ("Function Main(): Int32 { Var number = 1; Return number[0]; }", "Expression002"),
        ("Function Main(): Int32 { Var value = 1; value += 1; Return value; }", "Binding002"),
        ("Function Main(): Int32 { If (1 && True) { Return 1; } Return 0; }", "Expression001"),
        ("Function Main(): Int32 { Var capture = 1; Var f = Function (value) => value + capture; Return f(1); }", "unknown value"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.16 expressions and evaluation order passed")
