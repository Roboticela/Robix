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

    (packages / "Flow.rx").write_text("Syntax When = If;")
    script = """Import Flow;
Mut Var result: Int32 = 0;
When (True) { result = 42; }
Return result;
"""
    src.write_text(script)
    run(compiler, "--script", src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    src.write_text(script.replace("When (True)", "When (1)"))
    run(compiler, "--script", src, ir, expected=1, diagnostic=":3:1: When: expected Bool")
    src.write_text(script.replace("Import Flow;", ""))
    run(compiler, "--script", src, ir, expected=1)
    (packages / "OtherFlow.rx").write_text("Syntax When = While;")
    for imports in ["Import Flow; Import OtherFlow;", "Import OtherFlow; Import Flow;"]:
        src.write_text(script.replace("Import Flow;", imports))
        run(compiler, "--script", src, ir, expected=1, diagnostic="conflicting syntax name")

    src.write_text("""
Struct Answer {
    Var code: Int32;
    Function Call(): Int32 { Return code; }
}
Function Consume(text: String): Void { Return; }
Function Add(left: Int16, right: Int16): Int16 { Return left + right; }
Function Keep<T: Integer>(value: T): T { Return value; }
Function Main(): Int32 {
    Consume(String("hello"));
    Var callable = Answer(42);
    Mut Var changing = 1;
    Var copy = changing;
    Var borrowed = Ref(changing);
    changing = 2;
    If (ReadRef(borrowed) != 2) { Return 11; }
    If (copy != 1) { Return 12; }
    Var empty: Ptr? = Null;
    Var present = Some("address");
    Var word = Require(present);
    If (empty != Null) { Return 1; }
    If (SameAddress(word, Require(present)) == False) { Return 9; }
    If (Keep<Int8>(Int8(-1)) != Int8(-1)) { Return 10; }
    If (Add(Int16(-4), Int16(5)) != Int16(1)) { Return 2; }
    If (WrappingAdd(UInt8(255), UInt8(1)) != UInt8(0)) { Return 3; }
    If (SaturatingMultiply(Int8(-40), Int8(4)) != Int8(-128)) { Return 4; }
    If (SaturatingAdd(UInt64(18446744073709551615), UInt64(1)) != UInt64(18446744073709551615)) { Return 5; }
    If ((Float32(1.5) * Float32(2.0)) != Float32(3.0)) { Return 6; }
    If ((USize(7) + USize(2)) != USize(9)) { Return 7; }
    If ('A' == 'B') { Return 8; }
    Return callable();
}
""")
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    lowered = build / "types.bc"
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    for body, diagnostic in [
        ("Var value: Int8 = 1; Return 0;", "expected Int8, found Int32"),
        ("Var value: Int8 = Int8(128); Return 0;", "literal exceeds Int8 range"),
        ("Var value: Ptr = Null; Return 0;", "expected Ptr, found Ptr?"),
        ("Var value: Int32; Return value;", "expected '='"),
        ("Return 2147483647 + 1;", "Int32 arithmetic overflow"),
    ]:
        src.write_text("Function Main(): Int32 { " + body + " }")
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    model = """
Interface Readable { Function Read(): Int32; }
Interface Measurable { Function Measure(): Int32; }
Abstract Class Base {
    Public Var number: Int32;
    Abstract Function Read(): Int32;
    Virtual Function Measure(): Int32 { Return number; }
    Static Function Version(): Int32 { Return 1; }
}
Sealed Class Counter: Base, Readable, Measurable {
    Private Var adjustment: Int32;
    Override Function Read(): Int32 { Return number + adjustment; }
    Public Property Total: Int32 { Return number + adjustment; }
}
Struct Wrapper {
    Var counter: Counter;
    Function Read(): Int32 { Return counter.Total; }
}
Function ReadThrough(value: Readable): Int32 { Return value.Read(); }
Function MeasureThrough(value: Measurable): Int32 { Return value.Measure(); }
Function Main(): Int32 {
    Var counter = Counter(40, 2);
    Var wrapper = Wrapper(counter);
    If (counter.number != 40) { Return 1; }
    If (Counter.Version() != 1) { Return 2; }
    If (MeasureThrough(counter) != 40) { Return 3; }
    If (wrapper.Read() != 42) { Return 4; }
    Return ReadThrough(counter);
}
"""
    src.write_text(model)
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    for source, diagnostic in [
        (model.replace("Return ReadThrough(counter);", "Return counter.adjustment;"), "private field"),
        (model.replace("Var counter = Counter(40, 2);", "Var counter = Base(40);"), "cannot construct abstract"),
        (model.replace("Struct Wrapper", "Class Wrapper: Counter"), "cannot inherit"),
        (model.replace("Override Function Read", "Function Read"), "missing Override"),
        (model.replace("Function MeasureThrough(value: Measurable): Int32",
                       "Function MeasureThrough(value: Measurable): Measurable"), "unknown type"),
        (model.replace("Return ReadThrough(counter);", "Return ReadThrough(42);"), "expected implementation"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    memory = """
Function Main(): Int32 {
    Var owner = Own(10);
    Var moved = Move(owner);
    Var raw = Allocate(12);
    Var adopted = Adopt(raw);
    Var manual = Detach(moved);
    WriteCell(manual, 30);
    Mut Var code = ReadCell(adopted) + ReadCell(manual);
    Release(manual);
    If (True) {
        Var scratch = Own(0);
        Var borrow = MutRef(code);
        WriteRef(borrow, ReadRef(borrow) + ReadCell(scratch));
        Return ReadRef(borrow);
    }
    Return code;
}
"""
    src.write_text(memory)
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    instrumented = build / "ownership.ll"
    instrumented.write_text(ir.read_text().replace("@main(", "@robix_entry(")
                            .replace("@malloc(", "@track_alloc(").replace("@free(", "@track_release("))
    tracking = build / "ownership.c"
    tracking.write_text("""
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
static int32_t released[3];
static size_t count;
void *track_alloc(size_t bytes) { return malloc(bytes); }
void track_release(void *cell) {
    if (count == 3) abort();
    released[count++] = *(int32_t *)cell;
    free(cell);
}
extern int robix_entry(void);
int main(void) {
    return !(robix_entry() == 42 && count == 3 &&
             released[0] == 30 && released[1] == 0 && released[2] == 12);
}
""")
    run("clang", tracking, instrumented, "-o", app)
    run(app)
    for body, diagnostic in [
        ("Var cell = Allocate(1); Return 1;", "requires Release"),
        ("Var cell = Allocate(1); Release(cell); Release(cell); Return 1;", "live allocation"),
        ("Var cell = Own(1); Var next = Move(cell); Return ReadCell(cell);", "live allocation"),
        ("Var cell = Own(1); Release(cell); Return 1;", "requires a manual allocation"),
        ("Mut Var data = 1; Var loan = MutRef(data); Return data;", "conflicting access"),
        ("Mut Var data = 1; Var loan = MutRef(data); Var copy = loan; Return 1;", "cannot be copied"),
        ("Mut Var data = 1; Var read = Ref(data); Var loan = MutRef(data); Return 1;", "conflicting access"),
    ]:
        src.write_text("Function Main(): Int32 { " + body + " }")
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    (packages / "Language.rx").write_text("""
Function Pass(value: Int32): Int32 { Return value; }
Syntax Evaluate = Pass;
Syntax Define = Const;
Syntax Writable = Mut;
Syntax When = If;
Infix Function ToggleBy(value: Int32, mask: Int32): Int32 { Return value ^ mask; }
""")
    extensions = """Import Language;
Define ANSWER = 42;
Enum Status { Unknown = -1, Ready, Finished }
Function Main(): Int32 {
    Writable Var result: Int32 = 0;
    Var status = Status.Ready;
    When (status == Status.Ready) { result = Evaluate(ANSWER ToggleBy 0); }
    Return result;
}
"""
    src.write_text(extensions)
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    for source, diagnostic in [
        (extensions.replace("Evaluate(ANSWER ToggleBy 0)", "Evaluate(True)"),
         ":7:46: Evaluate: expected Int32"),
        (extensions.replace("ANSWER ToggleBy 0", "ANSWER ToggleBy True"), ":7:62: operand type mismatch"),
        (extensions.replace("Define ANSWER = 42;", "Define ANSWER = Pass(42);"), ":2:1: Define: expected a compile-time"),
        ("Async Function Main(): Int32 { Return 0; }", "Async syntax requires"),
        ("Function Main(): Int32 { Return Await(0); }", "Await syntax requires"),
        ("Function Main(): Int32 { Asm {} Return 0; }", "Asm syntax requires"),
        ("Class Item { Constructor() {} }", "expected 'Return'"),
        ("Class Item { Destructor() {} }", "expected 'Return'"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    generics = """
Interface Readable<T> { Function Read(): T; }
Struct Pair<T> {
    Var first: T;
    Var second: T;
}
Class Box<T>: Readable<T> {
    Var stored: T;
    Function Read(): T { Return stored; }
}
Function ReadThrough(box: Readable<Int32>): Int32 { Return box.Read(); }
Function Offset<Const Delta: Int32>(value: Int32): Int32 { Return value + Delta; }
Function Choose(value: Bool): Int32 { Return 1; }
Overload Function Choose(value: Int32): Int32 { Return value; }
Const DELTA = 2;
Function Main(): Int32 {
    Var box: Box<Int32> = Box<Int32>(40);
    Var alias = box;
    Var other = Box<Int32>(40);
    If (SameObject(box, alias) == False) { Return 3; }
    If (SameObject(box, other)) { Return 4; }
    If (Pair<Bool>(True, False) != Pair<Bool>(True, False)) { Return 5; }
    If (Pair<Bool>(True, False) == Pair<Bool>(True, True)) { Return 6; }
    If (Choose(False) != 1) { Return 7; }
    Return Choose(Offset<DELTA>(ReadThrough(box)));
}
"""
    src.write_text(generics)
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    for source, diagnostic in [
        (generics.replace("Offset<DELTA>", "Offset<ReadThrough(box)>"), "compile-time Int32"),
        (generics.replace("Choose(False)", "Choose(UInt8(1))"), "no exact overload"),
        (generics.replace("Choose(value: Int32): Int32", "Choose(value: Bool): Bool"),
         "duplicate overload signature"),
        (generics.replace("SameObject(box, other)", "box == other"), "value equality is unavailable"),
        ("Struct Node<T> { Var next: Node<T>; } Function Main(): Int32 { Var node = Node<Int32>(); Return 0; }",
         "recursive generic layout"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    lifecycle = """
Extern Function Record(value: Int32): Void;
Function Add(captured: Int32, argument: Int32): Int32 { Return captured + argument; }
Function Make(value: Int32): Function(Int32): Int32 { Return Bind(Add, value); }
Interface Readable { Function Read(): Int32; }
Class Resource: Readable {
    Private Var stored: Int32;
    Constructor(value: Int32) { Return Fields(value + 1); }
    Destructor() { Record(stored); Return; }
    Function Read(): Int32 { Return stored; }
}
Function ReadThrough(resource: Readable): Int32 { Return resource.Read(); }
Function Main(): Int32 {
    Var outer = Resource(1);
    If (True) {
        Var local = Resource(2);
        Var closure = Make(39);
        Return closure(ReadThrough(local));
    }
    Return 0;
}
"""
    src.write_text(lifecycle)
    run(compiler, src, ir)
    traced = build / "lifecycle.ll"
    traced.write_text(ir.read_text().replace("@main(", "@robix_entry("))
    harness = build / "lifecycle.c"
    harness.write_text("""
static int count, order[2];
void rx_Record(int value) { if (count < 2) order[count++] = value; }
extern int robix_entry(void);
int main(void) {
    return !(robix_entry() == 42 && count == 2 && order[0] == 3 && order[1] == 2);
}
""")
    run("clang", harness, traced, "-o", app)
    run(app)
    src.write_text(lifecycle.replace("Record(stored); ", ""))
    run(compiler, src, ir)
    run("opt", "-passes=function(loweratomic),default<O2>", ir, "-o", lowered)
    run("lli", "--force-interpreter", lowered, expected=42)
    for source, diagnostic in [
        (lifecycle.replace("Var outer = Resource(1);", "Var outer = Resource(1); Var copy = outer;"),
         "fresh immutable local owner"),
        (lifecycle.replace("ReadThrough(local)", "ReadThrough(Resource(2))"), "before borrowing"),
        (lifecycle.replace("ReadThrough(local)", "Resource(2).Read()"), "before accessing"),
        (lifecycle.replace("Function ReadThrough(resource: Readable)", "Function ReadThrough(resource: Resource)"),
         "require an inferred local owner"),
        (lifecycle.replace("Fields(value + 1)", "Fields(True)"), "expected Int32, found Bool"),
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
