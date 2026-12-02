"""Build and exercise the edition-1 compiler with clang++ and clang on PATH."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
EXAMPLES = ROOT / "Examples"
EXE = ".exe" if os.name == "nt" else ""


def run(*args, expected=0, diagnostic=None):
    result = subprocess.run(args, capture_output=True, text=True)
    assert result.returncode == expected, (args, result.returncode, result.stderr)
    if diagnostic:
        assert diagnostic in result.stderr, result.stderr
    return result.stdout


def verify(build):
    compiler = build / ("Robixc" + EXE)
    ir = build / "test.ll"
    app = build / ("program" + EXE)
    run("clang++", "-std=c++17", ROOT / "Source/Robixc.cpp", "-o", compiler)
    for file, status in [("ExitStatus.rx", 42), ("ObjectExitCode.rx", 7), ("Functions.rx", 42)]:
        run(compiler, EXAMPLES / file, ir)
        default = ir.read_bytes()
        run(compiler, "--edition", "1", EXAMPLES / file, ir)
        assert ir.read_bytes() == default
        run("clang", ir, "-o", app)
        run(app, expected=status)
    run(compiler, "--edition", "2", EXAMPLES / "ExitStatus.rx", ir,
        expected=1, diagnostic="Unsupported Robix edition")

    src = build / "Case.rx"
    for body, error in [
        ("Return True;", "expected Int32"),
        ("Var x = 7; Var x = 8; Return x;", "duplicate local"),
        ("Return 2147483648;", "exceeds Int32 range"),
        ("Return 3 MaskedBy 4;", "expected ';'"),
        ("Return Load(0);", "unknown value"),
        ("Return Unsafe(Load(0));", "expected Ptr"),
    ]:
        src.write_text("Function Main(): Int32 { " + body + " }")
        run(compiler, src, ir, expected=1, diagnostic=error)
    src.write_text("Const ONE = 1; Const ONE = 2; Function Main(): Int32 { Return ONE; }")
    run(compiler, src, ir, expected=1, diagnostic="duplicate")
    src.write_text("Function Id<T>(x: T): T { Return 1; } Function Main(): Int32 { Return 0; }")
    run(compiler, src, ir, expected=1, diagnostic="expected $T")

    src.write_text("""
Class Pair {
    Var flag: Bool;
    Var code: Int32;
    Function Code(): Int32 { Return code; }
}
Function Pick<T>(first: T, second: T): T { Return second; }
Function Main(): Int32 {
    Var flag = Pick<Bool>(False, True);
    Return Pick<Pair>(Pair(flag, 7), Pair(flag, 42)).Code();
}
""")
    run(compiler, src, ir)
    assert "MaskedBy" not in ir.read_text()
    run("clang", ir, "-o", app)
    run(app, expected=42)

    packages = build / "Packages"
    packages.mkdir()
    (packages / "Digits.rx").write_text(
        "Infix Function Next(a: Int32, b: Int32): Int32 { Return b; }")
    src.write_text("Import Digits; Import Digits; Function Main(): Int32 { Return 1 Next 2 ^ 3; }")
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=1)
    src.write_text("Import Digits; Function Main(): Int32 { Return Next(1, 2); }")
    run(compiler, src, ir, expected=1, diagnostic="expected infix use")
    (packages / "Digits.rx").write_text("Import Digits;")
    run(compiler, src, ir, expected=1, diagnostic="cyclic import")

    src.write_text("""
Interface Readable { Function Read(): Int32; }
[Example] Struct Counter: Readable {
    Var count: Int32;
    Function Read(): Int32 { Return count; }
}
Function Main(): Int32 {
    Var counter = Counter((6 * 7) + 0);
    If (True & True) { Return counter.Read(); }
    Return 0;
}
""")
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    for source, diagnostic in [
        ("Interface Readable { Function Read(): Int32; } Struct Counter: Readable {}",
         "does not implement Readable.Read"),
        ("Function Main(): Int32 { Var While = 0; Return 0; }", "reserved keyword"),
        ("Function Make<T>(): T { Return 0; }", "requires a borrowed parameter"),
        ("[Example] Import Bits;", "attribute requires a declaration"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    # Exercise the raw memory boundary from C with storage owned by the caller.
    src.write_text("""
Function Exchange(p: Ptr, n: Int32): Int32 {
    Var old = Unsafe(Load(p));
    Unsafe(Store(p, n));
    Return old;
}
Function Mix(x: Int32, y: Int32): Int32 { Return x ^ y; }
Function Main(): Int32 { Return 0; }
""")
    run(compiler, src, ir)
    # Rename the application entry so the C integration harness can supply main.
    ir.write_text(ir.read_text().replace("@main(", "@robix_entry("))
    harness = build / "memory.c"
    harness.write_text("""
#include <stdint.h>
extern int32_t exchange(void *, int32_t) __asm__("Robix.Exchange");
int main(void) {
    int32_t cell = 17;
    int32_t old = exchange(&cell, 42);
    return old == 17 && cell == 42 ? 0 : 1;
}
""")
    run("clang", "-O2", harness, ir, "-o", app)
    run(app)

    # Native performance objective for scalar XOR: no extra machine instructions
    # over equivalent C at the same optimization level on the same target.
    baseline = build / "mix.c"
    baseline.write_text("#include <stdint.h>\nint32_t mix(int32_t x,int32_t y){return x^y;}")
    def instructions(source, symbol):
        assembly = run("clang", "-O2", "-S", source, "-o", "-")
        label = re.search(r"^_?" + re.escape(symbol) + r":.*$", assembly, re.M)
        assert label, assembly
        sequence = []
        for line in assembly[label.end():].splitlines():
            line = line.split("#")[0].split("//")[0].strip()
            if line.startswith("ret"):
                return sequence + ["ret"]
            if line and line[0].isalpha() and not line.endswith(":"):
                sequence.append(line.split()[0])
        raise AssertionError("missing return instruction")
    native = instructions(ir, "Robix.Mix")
    reference = instructions(baseline, "mix")
    assert native == reference, (native, reference)
    print("Native XOR matches C:", ", ".join(native))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        verify(Path(directory))
    print("Edition 1 checks passed")
