"""Exercise interface inheritance, properties, method arguments, and receiver selection."""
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

    source.write_text("""Interface Numeric {
    Property Number: Int32;
    Function Add(value: Int32) -> Int32;
}
Interface Extended: Numeric { Function Other(): Int32; }
Class BaseItem {
    Var number: Int32;
    Virtual Function Add(value: Int32): Int32 { Return This.number + value; }
}
Class Item: BaseItem, Extended {
    Sealed Override Function Add(value: Int32): Int32 { Return Base.Add(value) + 1; }
    Property Number: Int32 { Return This.number; }
    Function Other(): Int32 { Return This.Add(1); }
}
Function ReadThrough(value: Extended): Int32 {
    Var projected = value As Numeric;
    If (projected.Number != 39 || value.Other() != 41) { Return 1; }
    Return projected.Add(value: 2);
}
Function Main(): Int32 => ReadThrough(Item(39));
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Import Robix.Core.{Disposable};
Struct Resource {
    Var released: Bool;
}
Struct Handle: Disposable {
    Var succeeds: Bool;
    Function Dispose(): Bool { Return succeeds; }
}
Function ReleaseOne(value: Disposable): Bool { Return value.Dispose(); }
Function Main(): Int32 {
    If (ReleaseOne(Handle(True)) && !ReleaseOne(Handle(False))) { Return 42; }
    Return 0;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Import Robix.Core.{Error, Exception};
Struct Failure: Exception {
    Function Code(): Int32 { Return 42; }
    Function Message(): String { Return String("failed"); }
}
Function Read(value: Exception): Int32 {
    Var diagnostic = value As Error;
    If (diagnostic.Message() == String("failed")) { Return diagnostic.Code(); }
    Return 0;
}
Function Main(): Int32 => Read(Failure());
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for text, code in (
        ("Interface Cycle: Cycle {}", "Interface001"),
        ("Interface Left { Property Number: Int32; } Interface Right { Property Number: Bool; } "
         "Interface Both: Left, Right {}", "Interface001"),
        ("Interface Readable { Function Read(value: Int32): Int32; } "
         "Class Item: Readable { Function Read(): Int32 { Return 0; } }", "does not implement"),
        ("Import Robix.Core.{Error}; Struct Failure: Error { Function Code(): Int32 { Return 42; } }", "does not implement"),
        ("Import Robix.Core.{Exception}; Struct Failure: Exception { Function Code(): Int32 { Return 42; } }", "does not implement"),
        ("Import Robix.Core.{Disposable}; Struct Handle: Disposable { Function Dispose(): Int32 { Return 42; } }", "does not implement"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.27 interface inheritance, explicit receivers, and dispatch passed")
