"""Verify explicit accessors, property assignment, and indexer dispatch."""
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

    source.write_text("""Interface Readable { Property Total: Int32; }
Class Counter: Readable {
    Private Mut Var backing: Int32;
    Mut Property Increment: Int32;
    Property Value: Int32 {
        Get { Return backing; }
        Set(backing);
    }
    Property Total: Int32 { Get { Return backing + Increment; } }
    Function At(index: Int32): Int32 { Return backing + index; }
    Static Property Start: Int32 { Get { Return 30; } }
}
Function Measure(value: Readable): Int32 => value.Total;
Function Main(): Int32 {
    Mut Var counter = Counter(0, 0);
    counter.Value = Counter.Start;
    counter.Value += 10;
    counter.Increment = 2;
    If (counter[2] != 42) { Return 1; }
    Return Measure(counter);
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, code in (
        ("Class Item { Property ReadOnly: Int32 { Return 1; } } Function Main(): Int32 { "
         "Mut Var value = Item(); value.ReadOnly = 2; Return 0; }", "Property001"),
        ("Class Item { Var item: Int32; Property Value: Int32 { Get { Return item; } Set(item); } }", "Property001"),
        ("Class Item { Private Mut Var item: Int32; Property Value: Int32 { Get { Return item; } Private Set(item); } } "
         "Function Main(): Int32 { Mut Var value = Item(1); value.Value = 2; Return 0; }", "private member"),
        ("Class Item { Property Bad: Int32 { Set(field); } }", "Property001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.28 properties, accessors, and indexers passed")
