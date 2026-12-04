"""Build and exercise the edition-1 compiler with clang++ and clang on PATH."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Build import interpret_ir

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
        run(compiler, "--Edition", "1", EXAMPLES / file, ir)
        assert ir.read_bytes() == default
        run("clang", ir, "-o", app)
        run(app, expected=status)
    run(compiler, "--Edition", "2", EXAMPLES / "ExitStatus.rx", ir,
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
    run(compiler, "--Script", src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    src.write_text(script.replace("When (True)", "When (1)"))
    run(compiler, "--Script", src, ir, expected=1, diagnostic=":3:1: note Expanded package syntax When")
    src.write_text(script.replace("Import Flow;", ""))
    run(compiler, "--Script", src, ir, expected=1)
    (packages / "OtherFlow.rx").write_text("Syntax When = While;")
    for imports in ["Import Flow; Import OtherFlow;", "Import OtherFlow; Import Flow;"]:
        src.write_text(script.replace("Import Flow;", imports))
        run(compiler, "--Script", src, ir, expected=1, diagnostic="conflicting syntax name")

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
    runtime = build / "InterpreterMemory.ll"
    run("clang", "-I", ROOT / "Source", "-O0", "-S", "-emit-llvm", ROOT / "Bootstrap/InterpreterMemory.c", "-o", runtime)
    assert interpret_ir(ir, build, runtime) == 42
    for body, diagnostic in [
        ("Var value: Int8 = Int32(1); Return 0;", "expected Int8, found Int32"),
        ("Var value: Int8 = Int8(128); Return 0;", "literal exceeds Int8 range"),
        ("Var value: Ptr = Null; Return 0;", "expected Ptr, found Ptr?"),
        ("Var value: Int32; Return value;", "Binding001"),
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
    assert interpret_ir(ir, build, runtime) == 42
    for source, diagnostic in [
        (model.replace("Return ReadThrough(counter);", "Return counter.adjustment;"), "private field"),
        (model.replace("Var counter = Counter(40, 2);", "Var counter = Base(40);"), "cannot construct abstract"),
        (model.replace("Struct Wrapper", "Class Wrapper: Counter"), "cannot inherit"),
        (model.replace("Override Function Read", "Function Read"), "missing Override"),
        (model.replace("Function MeasureThrough(value: Measurable): Int32",
                       "Function MeasureThrough(value: Measurable): Measurable"), "Type004"),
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
    assert interpret_ir(ir, build, runtime) == 42
    instrumented = build / "ownership.ll"
    instrumented.write_text(ir.read_text().replace("@main(", "@robix_entry(")
                            .replace("@malloc", "@track_alloc").replace("@free", "@track_release"))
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
    assert interpret_ir(ir, build, runtime) == 42
    for source, diagnostic in [
        (extensions.replace("Evaluate(ANSWER ToggleBy 0)", "Evaluate(True)"),
         "Expanded package syntax Evaluate"),
        (extensions.replace("ANSWER ToggleBy 0", "ANSWER ToggleBy True"), "Package operator declared here"),
        (extensions.replace("Define ANSWER = 42;", "Define ANSWER = Pass(42);"), "Expanded package syntax Define"),
        ("Async Function Main(): Int32 { Return 0; }", "Async requires a hosted concrete function"),
        ("Function Main(): Int32 { Return Await(NoTask()); }", "Await requires an Async call"),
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
    assert interpret_ir(ir, build, runtime) == 42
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
    Destructor() { Unsafe(Record(stored)); Return; }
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
    src.write_text(lifecycle.replace("Unsafe(Record(stored)); ", ""))
    run(compiler, src, ir)
    assert interpret_ir(ir, build, runtime) == 42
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

    resources = """
Class Cells {
    Private Var automatic: Owned Int32;
    Private Var explicit: Manual Int32;
    Constructor() { Return Fields(19, 23); }
    Destructor() { Release(explicit); Return; }
    Function Read(): Int32 { Return ReadCell(automatic) + ReadCell(explicit); }
}
Function Main(): Int32 { Var cells = Cells(); Return cells.Read(); }
"""
    src.write_text(resources)
    run(compiler, src, ir)
    run("clang", ir, "-o", app)
    run(app, expected=42)
    broken = build / "partial.ll"
    broken.write_text(ir.read_text().replace("@malloc(", "@checked_malloc(")
                      .replace("@free", "@checked_free").replace("@llvm.trap(", "@construction_failed("))
    allocator = build / "partial.c"
    allocator.write_text("""
#include <stdlib.h>
static void *first;
void *checked_malloc(size_t size) {
    if (first) return NULL;
    first = malloc(size);
    return first;
}
void checked_free(void *p) {
    if (!first || first != p) exit(1);
    free(p);
    first = NULL;
}
void construction_failed(void) { exit(first != NULL); }
""")
    run("clang", allocator, broken, "-o", app)
    run(app)
    for source, diagnostic in [
        (resources.replace("Release(explicit); ", ""), "requires Release"),
        (resources.replace("Return ReadCell(automatic)", "Release(explicit); Return ReadCell(automatic)"),
         "cannot transfer a borrowed resource field"),
        ("Function Main(): Int32 { Var a = Arena(1); Var b = Arena(1); "
         "Var ticket = GroupAdd(a, 42); Return GroupRead(b, ticket); }", "expected $Ticket:"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)

    src.write_text("""
Extern Function Reserve(bytes: USize): Ptr?;
Extern Function Dispose(address: Ptr): Void;
Allocator Custom = Reserve, Dispose;
Function Main(): Int32 {
    Var owned = OwnWith(Custom, 42);
    Var manual = Detach(owned);
    Var adopted = Adopt(manual);
    Return ReadCell(adopted);
}
""")
    run(compiler, src, ir)
    assert "call void @rx_Dispose" in ir.read_text()
    assert "declare void @free" not in ir.read_text()

    unwind = """
Extern Function Record(value: Int32): Void;
Class Resource {
    Private Var value: Int32;
    Destructor() { Unsafe(Record(value)); Return; }
}
Function Descend(depth: Int32): Int32 {
    Var resource = Resource(depth);
    If (depth == 1) {
        Var absent = Require(Null);
        Return 0;
    }
    Return Descend(depth - 1);
}
Function Main(): Int32 {
    Return Descend(3);
}
"""
    src.write_text(unwind)
    run(compiler, src, ir)
    checked = build / "Unwind.ll"
    instrumented_ir = ir.read_text().replace("declare void @rx_Record(i32 %arg.value)", "")
    instrumented_ir = instrumented_ir.replace("@llvm.trap", "@check_unwind")
    instrumented_ir = instrumented_ir.replace("declare void @check_unwind()", "")
    checked.write_text(instrumented_ir + """
@release_order = internal global i32 0
declare void @exit(i32)
define void @rx_Record(i32 %value) {
    %prior = load i32, ptr @release_order
    %shift = mul i32 %prior, 10
    %next = add i32 %shift, %value
    store i32 %next, ptr @release_order
    ret void
}
define void @check_unwind() {
    %order = load i32, ptr @release_order
    %correct = icmp eq i32 %order, 123
    %status = select i1 %correct, i32 42, i32 1
    call void @exit(i32 %status)
    unreachable
}
""")
    run("clang", checked, "-o", app)
    run(app, expected=42)
    assert interpret_ir(checked, build, runtime) == 42
    failure = build / "Failure.ll"
    failure.write_text(checked.read_text().replace("call void @check_unwind()", "call void @llvm.trap()")
                       + "\ndeclare void @llvm.trap()\n")
    assert interpret_ir(failure, build, runtime) == 1

    bounds = """
Function Access(index: Int32): Int32 {
    Var buffer = Buffer(3);
    BufferWrite(buffer, index, 42);
    Return BufferRead(buffer, index);
}
Function Main(): Int32 { Return Access(2); }
"""
    src.write_text(bounds)
    run(compiler, src, ir)
    run("clang", "-O2", ir, "-o", app)
    run(app, expected=42)
    assert interpret_ir(ir, build, runtime) == 42
    for index in [-1, 3]:
        src.write_text(bounds.replace("Access(2)", f"Access({index})"))
        run(compiler, src, ir)
        assert interpret_ir(ir, build, runtime) == 1
        optimized_check = build / "BoundsCheck.ll"
        optimized_check.write_text(ir.read_text().replace("@llvm.trap", "@bounds_failure")
                                   .replace("declare void @bounds_failure()", "") + """
declare void @exit(i32)
define void @bounds_failure() {
    call void @exit(i32 1)
    unreachable
}
""")
        run("clang", "-O2", optimized_check, "-o", app)
        run(app, expected=1)
    src.write_text("""
Function Main(): Int32 {
    Var heap = Allocate(1);
    If (True) {
        Var loan = MutBorrowCell(heap);
        WriteRef(loan, 42);
    }
    Var answer = ReadCell(heap);
    Release(heap);
    Return answer;
}
""")
    run(compiler, src, ir)
    assert interpret_ir(ir, build, runtime) == 42
    for source, diagnostic in [
        (bounds.replace("BufferRead(buffer, index)", "BufferRead(buffer, -1)"), "buffer index -1 out of bounds"),
        (bounds.replace("BufferWrite(buffer, index", "BufferWrite(buffer, 3"), "buffer index 3 out of bounds"),
        ("Function Main(): Int32 { Var a = Allocate(1); Var loan = BorrowCell(a); Release(a); Return ReadRef(loan); }",
         "conflicting access to borrowed binding 'a'"),
        ("Function Main(): Int32 { Var a = Own(1); Var loan = BorrowCell(a); Var next = Move(a); Return ReadRef(loan); }",
         "conflicting access to borrowed binding 'a'"),
        ("Function Main(): Int32 { Var a = Own(1); a = Own(2); Return 0; }",
         "cannot reassign ownership binding"),
        ("[SuppressSafety] Function Main(): Int32 { Return 0; }", "cannot be suppressed"),
        ("Unsafe Extern Function ReadNative(): Int32; Function Main(): Int32 { Return ReadNative(); }",
         "native resource call 'ReadNative' requires Unsafe"),
    ]:
        src.write_text(source)
        run(compiler, src, ir, expected=1, diagnostic=diagnostic)
    src.write_text("Unsafe Extern Function ReadNative(): Int32; "
                   "Function Main(): Int32 { Return Unsafe(ReadNative()); }")
    run(compiler, src, ir)
    assert "call i32 @rx_ReadNative()" in ir.read_text()

    growth = """
Function Visiting(depth: Int32): Int32 {
    Var scratch = Buffer(4);
    BufferWrite(scratch, 0, 42);
    If (depth == 0) { Return BufferRead(scratch, 0); }
    Return Visiting(depth - 1);
}
Function Main(): Int32 {
    Mut Var remaining = 3;
    While (remaining != 0) {
        Var scoped = Own(remaining);
        remaining = ReadCell(scoped) - 1;
    }
    Return Visiting(3);
}
"""
    src.write_text(growth)
    analysis = subprocess.run([compiler, "--MemoryReport", "--StackBudget", "8192", src, ir],
                              capture_output=True, text=True, check=True).stderr
    assert "recursive calls=yes" in analysis and "sites in loop bodies=1" in analysis, analysis
    run("clang", "-O2", ir, "-o", app)
    run(app, expected=42)
    assert interpret_ir(ir, build, runtime) == 42
    run(compiler, "--StackBudget", "100", src, ir, expected=1, diagnostic="stack budget exceeded")
    run(compiler, "--StackBudget", "1300", src, ir)
    assert interpret_ir(ir, build, runtime) == 1

    (packages / "Effects.rx").write_text("""
Function Bump(value: Int32): Int32 { Return value + 1; }
MemoryEffect Bump = NoAllocation;
""")
    contracts = """
Import Effects;
Function Compute(): Int32 {
    Mut Var value = Bump(41);
    ScopeBudget(128) {
        Var scratch = Buffer(2);
        BufferWrite(scratch, 0, value);
        value = BufferRead(scratch, 0);
    }
    Return value;
}
MemoryBudget Compute = 1024;
Struct Pair { Var first: Int32; Var second: Int32; }
MemoryBudget Pair = 128;
Function Main(): Int32 { Return Compute(); }
"""
    src.write_text(contracts)
    run(compiler, "--StrictGrowth", src, ir)
    assert interpret_ir(ir, build, runtime) == 42
    for source, diagnostic in [
        (contracts.replace("ScopeBudget(128)", "ScopeBudget(1)"), "scope stack budget exceeded"),
        (contracts.replace("MemoryBudget Compute = 1024", "MemoryBudget Compute = 1"),
         "local stack budget exceeded"),
        (contracts.replace("MemoryBudget Pair = 128", "MemoryBudget Pair = 1"),
         "object storage budget exceeded"),
        (growth, "recursive growth requires"),
        ("Extern Function Start(): Int32; GrowthRisk Start = Task; "
         "Function Main(): Int32 { Return Unsafe(Start()); }", "unresolved Task growth"),
        ("Extern Function Open(): Int32; GrowthRisk Open = File; "
         "Function Main(): Int32 { Return Unsafe(Open()); }", "unresolved File growth"),
        ("Extern Function External(): Int32; Function Main(): Int32 { Return Unsafe(External()); }",
         "unresolved external memory growth"),
        ("Function Grow(): Int32 { Var allocation = Own(1); Return ReadCell(allocation); } "
         "Function CallGrow(): Int32 { Return Grow(); } MemoryEffect CallGrow = NoAllocation; "
         "Function Main(): Int32 { Return CallGrow(); }", "NoAllocation contract violated"),
    ]:
        src.write_text(source)
        run(compiler, "--StrictGrowth", src, ir, expected=1, diagnostic=diagnostic)
    src.write_text(growth)
    run(compiler, "--StrictGrowth", "--StackBudget", "8192", src, ir)
    assert interpret_ir(ir, build, runtime) == 42

    hardware = """
Permit Hardware;
Packed Struct Packet {
    Var tag: UInt8;
    Padding 2;
    Var payload: Int32;
}
Function Callback(value: Int32): Int32 { Return value + 1; }
Extern SysV64 Function Foreign(value: Int32): Int32;
Function Main(): Int32 {
    If (OffsetOf(Packet, payload) != USize(3)) { Return 1; }
    If (SizeOf(Packet) != USize(7)) { Return 2; }
    If (AlignOf(Packet) != USize(1)) { Return 3; }
    Var packet = Packet(UInt8(1), 41);
    If (SwapEndian(UInt16(4660)) != UInt16(13330)) { Return 4; }
    If (ReadBits(WriteBits(UInt32(0), 4, 5, UInt32(19)), 4, 5) != UInt32(19)) { Return 5; }
    Var data = Buffer(4, 16);
    Var other = Buffer(4, 16);
    Var result = Buffer(4, 16);
    Var base = Unsafe(BufferAddress(data));
    Var byteAddress = Unsafe(Offset(base, ISize(4)));
    Var bits = Unsafe(AddressOf(byteAddress));
    Var roundTrip = Unsafe(AddressFrom(bits));
    Unsafe(DeviceStore(roundTrip, packet.payload));
    Var prior = Unsafe(AtomicAdd(roundTrip, 1));
    Unsafe(MemoryBarrier());
    If (prior != 41) { Return 6; }
    If (Unsafe(AtomicLoad(roundTrip)) != 42) { Return 7; }
    Unsafe(AtomicStore(roundTrip, 40));
    BufferWrite(other, 1, 1);
    Unsafe(SimdAdd4(result, data, other));
    Var callback = Unsafe(FunctionAddress(Callback));
    Return Unsafe(Foreign(Unsafe(CallNative(callback, BufferRead(result, 1)))));
}
Section Main = ".rxcode";
"""
    if subprocess.check_output(["clang", "-dumpmachine"], text=True).startswith("x86_64"):
        src.write_text(hardware)
        run(compiler, src, ir)
        support = build / "calling.c"
        support.write_text("__attribute__((sysv_abi)) int rx_Foreign(int value) { return value; }")
        run("clang", ir, support, "-o", app)
        run(app, expected=42)
        assert ".rxcode" in run("llvm-readobj", "--sections", app)
        assert "atomicrmw add" in ir.read_text() and "<4 x i32>" in ir.read_text()
        src.write_text(hardware.replace("Permit Hardware;", ""))
        run(compiler, src, ir, expected=1, diagnostic="requires Permit Hardware")
        src.write_text(hardware.replace("ReadBits(WriteBits(UInt32(0), 4, 5, UInt32(19)), 4, 5)",
                                        "ReadBits(UInt32(0), 30, 5)"))
        run(compiler, src, ir, expected=1, diagnostic="bit field lies outside")

    for source, diagnostic in [
        ("Interrupt Function Tick(frame: Ptr): Void { Return; }", "requires Permit Hardware"),
        ("Permit Hardware; Function Main(): Int32 { Var data = PinnedBuffer(1); Return 0; }",
         "hosted memory service in freestanding profile"),
        ("Permit Hardware; Extern Function Submit(address: Ptr, bytes: USize, mode: Int32): Bool; "
         "DmaContract Transfer = Submit, FromDevice;", "requires Unsafe Extern"),
    ]:
        src.write_text(source)
        run(compiler, "--Library", "--Freestanding", src, ir, expected=1, diagnostic=diagnostic)

    if subprocess.check_output(["clang", "-dumpmachine"], text=True).startswith("x86_64"):
        inline = """
Permit Hardware;
Function Main(): Int32 {
    Unsafe(Asm("nop", "", NoMemory, NoOwnership));
    Return Unsafe(Asm("movl $1, $0; addl $$1, $0", "=r,r,~{cc}", NoMemory, NoOwnership, 41));
}
"""
        src.write_text(inline)
        run(compiler, src, ir)
        run("clang", ir, "-o", app)
        run(app, expected=42)
        for variant, diagnostic in [
            (inline.replace("Permit Hardware;", ""), "requires Permit Hardware"),
            (inline.replace("NoMemory, NoOwnership, 41", "ReadMemory, NoOwnership, 41"),
             "memory effects must match"),
            (inline.replace("NoOwnership, 41", "Allocates, 41"), "requires NoOwnership"),
            (inline.replace("=r,r,~{cc}", "r,~{cc}"), "output constraint"),
        ]:
            src.write_text(variant)
            run(compiler, src, ir, expected=1, diagnostic=diagnostic)
    src.write_text("""
Permit Hardware;
Unsafe Extern Function Reserve(bytes: USize): Ptr?;
AssemblyContract Reserve = ReadWriteMemory, Allocates;
Function Main(): Int32 { Return 0; }
""")
    run(compiler, src, ir, expected=1, diagnostic="requires a matching Allocator")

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
