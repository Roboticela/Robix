"""Check higher-order invocation and immutable inline closure captures."""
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

    source.write_text("""Type Transform = Function(Int32): Int32;
Function Apply(transform: Transform, value: Int32) -> Int32 => transform(value);
Function Make(offset: Int32) -> Transform {
    Return Function [offset](value: Int32) -> Int32 { Return value + offset; };
}
Function Main() -> Int32 {
    Mut Var offset = 2;
    Var add = Function [offset](value) => value + offset;
    offset = 5;
    Return Apply(add, Apply(Make(10), 30));
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    lowered = work / "Callable.ll"
    run(compiler, lowered, "--Emit", "IR")
    ir = lowered.read_text(encoding="ascii")
    assert "%callable = type { ptr, i32 }" in ir
    assert "extractvalue %callable %arg.transform, 0" in ir
    assert "extractvalue %callable %arg.transform, 1" in ir

    source.write_text('''Function Main(): Int32 {
    Var transformed = Map { 1: (Function (value: Int32): Int32 => value + 2)(40),
                            2: (Function (value: Int32) { Return value * 2; })(21) };
    Return MapGet(transformed, 1);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    source.write_text("Function Main(): Int32 { Var broken = Map { 1 => 42 }; Return 0; }", encoding="ascii")
    for tool in (compiler, interpreter):
        run(tool, "--Verify", status=1, diagnostic="Collection004")

    for capture in ("Ref(number)", "MutRef(number)", "Move(number)", "Mut number", "unknown"):
        source.write_text(f"Function Main(): Int32 {{ Var number = 1; "
                          f"Var closure = Function [{capture}](value) => value; Return closure(0); }}",
                          encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic="Callable001")


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.23 anonymous functions and scalar captures passed")
