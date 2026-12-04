"""Verify standalone lexical scopes, reachability, and deterministic cleanup."""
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

    source.write_text("""Function Main(): Int32 {
    Mut Var answer = 40;
    ; {}
    {
        Var shared = Ref(answer);
        If (ReadRef(shared) != 40) { Return 1; }
        Var cell = Own(2);
        If (ReadCell(cell) != 2) { Return 2; }
    }
    answer += 2;
    ScopeBudget(1024) { Var cell = Own(answer); { Return ReadCell(cell); } }
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for statements, diagnostic in (
        ("{ Var value = 42; } Return value;", "unknown value"),
        ("{ Return 1; } Return 2;", "Flow001"),
        ("Return 1; Var value = 2;", "Flow001"),
        ("{ Panic; } Return 2;", "Flow001"),
        ("{ Var value = 42 } Return 0;", "expected ';'"),
        ("{ Var value = 42; Return 0;", "expected '}'"),
        ("{ Var owner = Allocate(42); } Return 0;", "manual allocation"),
    ):
        source.write_text(f"Function Main(): Int32 {{ {statements} }}", encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.20 blocks, scope exits, and reachability passed")
