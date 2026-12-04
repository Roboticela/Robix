"""Verify scalar constant functions and edition-one binding diagnostics."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    extension = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + extension) for name in ("Robixc", "Robix"))
    source = work / "Main.rx"

    def run(tool, *flags, status=0, diagnostic=None):
        process = subprocess.run([tool, source, *flags], capture_output=True, text=True, timeout=30)
        assert process.returncode == status, (process.args, process.stdout, process.stderr)
        if diagnostic:
            assert diagnostic in process.stderr, process.stderr

    source.write_text("""LanguageProfile Kernel;
Import Syntax Robix.Language.Metaprogramming.{CompileTime};
Const BASE = 10;
Const Function Double(value: Int32): Int32 { Return value + value; }
Const Function Adjust(value: Int32, delta: Int32): Int32 {
    Return Double(value) + delta + BASE; // Only the return expression is evaluated.
}
CompileTime Function AtBuild(value: Int32): Int32 { Return Adjust(value, 11); }
@CompileTimeBudget(Bytes: 1024, Steps: 100)
CompileTime Function Calculate(): Int32 { Return AtBuild(10); }
Const RESULT: Int32 = Calculate();
Const PRECISE: Float32 = 0.25 + 0.5;
Const MATCH = PRECISE == Float32(0.75);
Const LABEL = 'A';
StaticAssert(Adjust(10, 11) == 41);
Function Main(): Int32 {
    Var immutable: Int32 = RESULT;
    Mut Var result = immutable;
    If (MATCH & (LABEL == 'A')) { result = result + 1; }
    Return result;
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Function Main(): Int32 { Var answer: Int32; Return 0; }", "Binding001"),
        ("Function Main(): Int32 { Var first = 1, second = 2; Return 0; }", "Binding001"),
        ("Function Main(): Int32 { Var answer = 1; answer = 2; Return answer; }", "Binding002"),
        ("Const ANSWER = 1; Function Main(): Int32 { ANSWER = 2; Return 0; }", "Binding003"),
        ("Function Run(): Int32 { Return 1; } Const ANSWER = Run();", "Binding004"),
        ("Const Function Loop(value: Int32): Int32 { Return Loop(value); }", "Binding004"),
        ("Const Function Run(): Int32 { Var temp = 1; Return temp; }", "Binding004"),
        ('StaticAssert(False, "configuration mismatch"); Function Main(): Int32 { Return 0; }', "configuration mismatch"),
        ("Function Check(): Bool { Return True; } StaticAssert(Check());", "Binding004"),
        ("CompileTime Function Value(): Int32 { Return 42; } Function Main(): Int32 => Value();", "Binding004"),
        ("LanguageProfile Kernel; CompileTime Function Value(): Int32 { Return 42; }", "Syntax005"),
        ("@CompileTimeBudget(1, 4096) CompileTime Function Value(): Int32 { Return 40 + 2; } "
         "Const ANSWER = Value();", "step budget exceeded"),
        ("@CompileTimeBudget(Steps: 100, Bytes: 64) CompileTime Function Value(): Int32 { Return 42; } "
         "Const ANSWER = Value();", "working memory budget exceeded"),
        ("CompileTime Function Inner(): Int32 { Return 19; } "
         "@CompileTimeBudget(Steps: 100, Bytes: 100) CompileTime Function Outer(): Int32 { Return Inner() + 23; } "
         "Const ANSWER = Outer();", "working memory budget exceeded"),
        ("@CompileTimeBudget(64, 256) Function Main(): Int32 => 42;", "Attribute002"),
        ("Function Main(): Int32 { Var value = 1; If (True) { Var value = 2; } Return value; }", "duplicate local"),
        ("Function Main(): Int32 { Var value = value; Return value; }", "unknown value"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.13 initialization, assignment, and constant function checks passed")
