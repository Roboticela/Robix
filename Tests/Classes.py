"""Exercise class fields, visibility, initialization, and member signatures."""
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
Abstract Class Base { Abstract Function Read(): Int32; }
Sealed Class Counter: Base, Readable {
    Public Mut Var count: Int32;
    Private Var extra: Int32;
    Private Const OFFSET = 2;
    Static Var Maximum: Int32 = 72;
    Const BONUS = OFFSET + 1;
    Constructor(initial: Int32) { Return Fields(initial, BONUS); }
    Override Function Read(): Int32 { Return count + extra; }
    Function Plus(delta: Int32) -> Int32 { Return count + delta; }
    Static Function Adjust(value: Int32): Int32 { Return value + OFFSET; }
    Static Property Default: Int32 { Return OFFSET; }
}
Function Main(): Int32 {
    Mut Var counter = Counter(20);
    counter.count = 39;
    If (counter.Plus(delta: 3) != Counter.Adjust(40)) { Return 1; }
    If (Counter.BONUS != 3 || Counter.Default != 2 || Counter.Maximum != 72) { Return 2; }
    Return counter.Read();
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Class Item { Var count: Int32; } Function Main(): Int32 { "
         "Mut Var value = Item(1); value.count = 2; Return 0; }", "Class001"),
        ("Class Item { Private Const LIMIT = 42; } Function Main(): Int32 => Item.LIMIT;", "private member"),
        ("Class Item { Static Mut Var count: Int32 = 1; }", "Modifier002"),
        ("Sealed Class Base {} Class Child: Base {}", "cannot inherit"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.24 class declarations, fields, constants, and methods passed")
