"""Check structural equality and hashing, identity, ordering, and checked casts."""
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

    source.write_text("""Interface Readable { Function Read(): Int32; }
Class BaseItem { Var count: Int32; Function Read(): Int32 { Return count; } }
Class Extended: BaseItem, Readable { Var extra: Bool; }
Struct Sample { Var values: Array<Int32, 2>; Padding 4; Var text: String; }
Function Main(): Int32 {
    Var left = Sample(Array<Int32, 2>(10, 20), String("hello"));
    Var right = Sample(Array<Int32, 2>(10, 20), String("he" "llo"));
    If (left != right || Hash(left) != Hash(right)) { Return 1; }
    If (String("hello") != StringView("hello") || Hash(String("hello")) != Hash(StringView("hello"))) { Return 2; }
    If (!(StringView("a") < String("b") && String("aa") > StringView("a"))) { Return 3; }
    If (Hash(Float64(-0.0)) != Hash(Float64(0.0))) { Return 4; }
    Var data = Extended(42, True);
    Var base = data As BaseItem;
    Var view = data As Readable;
    If (!SameObject(data, base) || !(data Is Readable)) { Return 5; }
    Var number = 42;
    Var first = Ref(number);
    Var second = Ref(number);
    If (!SameReference(first, second)) { Return 6; }
    Return view.Read();
}
""", encoding="ascii")
    run(interpreter, status=42)
    executable = work / ("Program" + extension)
    run(compiler, executable)
    assert subprocess.run([executable], timeout=30).returncode == 42

    for expression in ("Null As Ptr", "1 As Ptr", "StringView(\"text\") As String", "False As Int32"):
        source.write_text(f"Function Main(): Int32 {{ Var item = {expression}; Return 0; }}", encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic="Conversion001")


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.19 equality, identity, hashing, and conversions passed")
