"""Check type aliases, grouped declarations, references, arrays, and tuples."""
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

    source.write_text("""Import Robix.Language.{Tuple2};
Type Number = (Int32);
Type Pointer = (Ptr)?;
Type Pair = Array<Number, 2>;
Type Nested = Tuple2<Tuple2<Number, Bool>, Number>;
Type Callback = Function(Number): Number;
Function Echo(pair: Pair): Pair { Return pair; }
Function Identity(value: Number): Number { Return value; }
Function Main(): Int32 {
    Var pair: Pair = Echo(Pair(2, 3));
    Var tuple: Nested = Nested(Tuple2<Number, Bool>(Number(39), True), 3);
    Var absent: Pointer = Null;
    Var call: Callback = Identity;
    Mut Var number: Number = call(tuple.first.first);
    If (SizeOf(Pair) == USize(8)) {
        Var writer: MutRef<Number> = MutRef(number);
        WriteRef(writer, ReadRef(writer) + tuple.second);
    }
    Var reader: Ref<Number> = Ref(number);
    Return ReadRef(reader);
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Type Missing = Later; Type Later = Int32;", "Type001"),
        ("Type Unsupported = Void?;", "Type004"),
        ("Type Unsupported = Function(Int32): Bool;", "Type004"),
        ("Type Unsupported = Array<Int32, 0>;", "Type004"),
        ("Type Unsupported = Array<Int32, 1025>;", "Type004"),
        ("Type Unsupported = MutRef<Int32>;", "Type004"),
        ("Function Read(value: Ref<Int32>): Ref<Int32> { Return value; }", "Type004"),
        ("Type Self = Self;", "Type001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.14 fundamental type grammar passed")
