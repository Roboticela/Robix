"""Check inference, constraints, defaults, and generic method layouts."""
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
Struct Item: Readable {
    Var count: Int32;
    Function Read(): Int32 { Return count; }
}
Struct Box<T = Item> Where T: Struct & Readable {
    Var data: T;
}
Function Keep<T: Integer>(value: T) -> T Where T: Copyable => value;
Function Number<T = Int32>() -> Int32 Where T: Integer => 2;
Function Use<Const Number: Int32>(value: Int32): Int32 => value + Number;
Function Read(value: Readable): Int32 => value.Read();
Function Main(): Int32 {
    Var item = Box<>(Item(37));
    Var result = Keep(value: Read(item.data));
    Return Use<2 + 1>(result + Number<>());
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for text, code in (
        ("Struct Box<T: Integer> { Var data: T; } Function Main(): Int32 { Var result = Box<Bool>(True); Return 0; }", "Generic001"),
        ("Function Keep<T>(value: T): T Where U: Integer => value;", "Generic001"),
        ("Function Keep<T = Bool>(): Int32 Where T: Integer => 1;", "Generic001"),
        ("Struct Box<T> { Var data: Box<T>; } Type Bad = Box<Int32>;", "recursive generic"),
        ("Function Choose<T>(): Int32 => 1; Function Main(): Int32 => Choose();", "Generic001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.29 generics, constraint checking, inference, and defaults passed")
