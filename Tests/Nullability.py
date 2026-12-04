"""Check tagged nullable values, narrowing, safe access, and lazy fallback."""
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

    source.write_text("""Import Robix.Core.{Option};
Struct Item { Property Count: Int32; }
Function Fetch(value: Item?): Int32 {
    If (value != Null) { Return value.Count; }
    Return 0;
}
Function Keep(value: Int32?): Int32? => value;
Function Trip(): Int32 { Panic; }
Function Main(): Int32 {
    Var empty: Item? = Null;
    Var item = Some(Item(40));
    If (Fetch(item) != 40 || Fetch(Null) != 0) { Return 1; }
    If ((empty?.Count ?? 3) != 3 || (item?.Count ?? Trip()) != 40) { Return 2; }
    Var checked = Keep(Some(40));
    If (checked Is Int32) {
        If (checked != 40) { Return 3; }
    }
    Mut Var total: Int32? = Null;
    total ??= 2;
    total ??= Trip();
    Var option = Option<Int32>(True, Require(total));
    If (!option.present || Keep(Some(2)) != total) { Return 4; }
    Return (checked As Int32) + option.value;
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, code in (
        ("Struct Item { Var count: Int32; } Function Main(): Int32 { Var value: Item? = Null; Return value.count; }", "Null001"),
        ("Function Main(): Int32 { Var value: Int32 = Null; Return value; }", "Type001"),
        ("Function Main(): Int32 { Var value: Int32?; Return 0; }", "Binding001"),
        ("Class Item { Destructor() { Return; } } Type Value = Item?;", "Type004"),
        ("Function Main(): Int32 { Var value = 1; Return value ?? 2; }", "Null001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.30 tagged nullability, narrowing, safe access, and coalescing passed")
