"""Exercise branches, loop exits, cleanup, and range syntax through both tools."""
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

    source.write_text("""Import Syntax Robix.Language.{For, Repeat, Loop, Do};
Function Count(): Int32 { Return 3; }
Function Pick(value: Int32): Int32 {
    If (value == 1) { Return 1; }
    Else If (value == 2) { Return 2; }
    Else { Return 0; }
}
Function Main(): Int32 {
    Mut Var sum = 0;
    For (index In 0..<5) {
        Var owner = Own(index);
        If (index == 1) { Continue; }
        If (index == 4) { Break; }
        sum += ReadCell(owner);
    }
    For (last In Int32.Max ..= Int32.Max) {
        If (last == Int32.Max) { sum += 1; }
    }
    Repeat (Count()) { Loop { Break; } sum += 2; }
    Do { sum += 1; Continue; } While (sum < 15);
    Loop { sum += 5; If (sum >= 25) { Break; } }
    While (sum < 40) { sum += 5; }
    Return sum + Pick(2);
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42
    ir = work / "Program.ll"
    run(compiler, ir, "--Emit", "IR")
    assert ir.read_text().count("call i32 @Robix.Count()") == 1

    source.write_text('''Import Syntax Robix.Language.ControlFlow.{For};
Function Main(): Int32 {
    Mut Var total = 0;
    For (last In Int32.Max - 1 ...) { total += 1; }
    For (first In 40...) { total += first; Break; }
    Return total;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Function Main(): Int32 { Break; }", "Flow002"),
        ("Function Main(): Int32 { Continue; }", "Flow002"),
        ("Function Main(): Int32 { If (True) { Return 1; } Else { Return 2; } Return 3; }", "Flow001"),
        ("Function Main(): Int32 { If (1) { Return 1; } Return 0; }", "Type001"),
        ("Function Main(): Int32 { If True { Return 1; } Return 0; }", "expected '('"),
        ("Function Main(): Int32 { While (True) Break; Return 0; }", "expected '{'"),
        ("Function Main(): Int32 { Loop { Break; } Return 0; }", "Loop"),
        ("Import Syntax Robix.Language.ControlFlow.{For}; Function Main(): Int32 { "
         "For (index In 0... 1) {} Return 0; }", "Syntax001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.21 conditionals, loops, and loop exits passed")
