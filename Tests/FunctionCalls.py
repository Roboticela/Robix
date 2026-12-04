"""Exercise named functions, explicit forwards, and call-site argument checks."""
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

    source.write_text("""Forward Function IsOdd(value: Int32) -> Bool;
Function IsEven(value: Int32) -> Bool {
    If (value == 0) { Return True; }
    Return IsOdd(value - 1);
}
Function IsOdd(value: Int32) -> Bool {
    If (value == 0) { Return False; }
    Return IsEven(value - 1);
}
Function Add(first: Int32, second: Int32 = 2) -> Int32 => first + second;
Function Adjust(Mut value: Int32) -> Int32 { value += 1; Return value; }
Function Read(value: Ref<Int32>) -> Int32 => ReadRef(value);
Function Set(value: MutRef<Int32>) -> Void { WriteRef(value, 40); Return; }
Function Consume(value: Owned<Int32>) -> Int32 => ReadCell(value);
Function Sum(initial: Int32, ...items: Int32) -> Int32 {
    Mut Var index = 0;
    Mut Var result = initial;
    While (index < ArgumentCount(items)) {
        result += ArgumentAt(items, index);
        index += 1;
    }
    Return result;
}
Function Main() -> Int32 {
    Mut Var value = 0;
    Set(MutRef(value));
    If (!IsEven(6)) { Return 1; }
    If (Adjust(41) != 42 || Add(second: 4, first: 3) != 7) { Return 2; }
    If (Sum(1, ...Array<Int32, 2>(2, 3), 4) != 10 || Sum(1) != 1) { Return 3; }
    Var owned = Own(Read(Ref(value)));
    Return Add(first: Consume(Move(owned)));
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for text, code in (
        ("Function Bad(): Int32 {}", "Call002"),
        ("Forward Function Missing(): Int32;", "Call001"),
        ("Forward Function Bad(value: Int32): Int32; Function Bad(other: Int32): Int32 => other;", "Call001"),
        ("Function Add(first: Int32, second: Int32): Int32 => first + second; "
         "Function Main(): Int32 => Add(first: 1, 2);", "Call001"),
        ("Function Add(first: Int32): Int32 => first; Function Main(): Int32 => Add(other: 1);", "Call001"),
        ("Function Add(first: Int32): Int32 => first; Function Main(): Int32 => Add();", "Call001"),
        ("Function Sum(...items: Int32, last: Int32): Int32 => last;", "Call001"),
        ("Function Consume(value: Owned<Int32>): Int32 => ReadCell(value); "
         "Function Main(): Int32 { Var owner = Own(1); Var result = Consume(Move(owner)); Return ReadCell(owner); }", "Ownership001"),
        ("Function Write(first: MutRef<Int32>, second: MutRef<Int32>): Void { Return; } "
         "Function Main(): Int32 { Mut Var data = 0; Var reference = MutRef(data); Write(reference, reference); Return 0; }", "Call001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.22 function signatures, argument binding, and recursion checks passed")
