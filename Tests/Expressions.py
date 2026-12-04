"""Check expression lowering, array indexing, and lazy Boolean evaluation."""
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

    source.write_text("""Type Vector = Array<Int32, 2>;
Function At(values: Vector, index: Int32): Int32 { Return values[index]; }
Function Trip(): Bool { Panic; }
Function Increment(): Int32 { Return 1; }
Function Main(): Int32 {
    Var vec = Vector(1, 20);
    Var add = Function (value) => value + Increment();
    Var scale = Function (value: Int32): Int32 { Return value + value; };
    If (False && Trip()) { Return 1; }
    If (!(True || Trip())) { Return 2; }
    Mut Var result = -(-scale(At(vec, 1)));
    result += add(vec[0]);
    result ^= 0;
    Return +result;
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Collections.{Comprehension};
Function Main(): Int32 {
    Var input = Array<Int32, 2>(10, 11);
    Var items: List<Int32, 2> = List[For (item In input) => item * 2];
    Return items[0] + items[1];
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Type EmptyMap = Map<Int32, Bool, 0>;
Function Test(values: Set<UInt8, 0>): Bool => SetContains(values, 1);
Function Main(): Int32 {
    Var values: List<Int32, 0> = List[];
    Var empty: EmptyMap = Map {};
    Var populated: Map<UInt8, Int32, 1> = Map { 1: 42 };
    If (Test(Set {})) { Return 1; }
    Return MapGet(populated, 1);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Collections.{CollectionLiteral};
Function Sum(values: List<Int32, 2>): Int32 => values[0] + values[1];
Function Main(): Int32 {
    Var values = List[19, 23];
    Var iterator = Iterate(values);
    If (IteratorLength(iterator) != 2) { Return 1; }
    Mut Var total = 0;
    While (IteratorNext(iterator)) { total += IteratorCurrent(iterator); }
    If (IteratorNext(iterator) || total != Sum(values)) { Return 2; }
    Return total;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for body in (
        "Var cursor = Iterate([1]); Return IteratorCurrent(cursor);",
        "Var cursor = Iterate([1]); While (IteratorNext(cursor)) {} Return IteratorCurrent(cursor);",
    ):
        source.write_text(f"Function Main(): Int32 {{ {body} }}", encoding="ascii")
        run(interpreter, "--Json", status=1, diagnostic="iteratorCurrent")

    source.write_text('''Function Check(value: Int32): Int32 {
    If (value != 21) { Panic; }
    Return value;
}
Function Main(): Int32 {
    Var cursor = MapIterate([21, 0], Check);
    If (!IteratorNext(cursor)) { Return 1; }
    Var result = IteratorCurrent(cursor) + IteratorCurrent(cursor);
    EndIteration(cursor);
    Return result;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Iterator Function Pair(value: Int32): Int32 { Yield value; Yield value + 2; }
Function Main(): Int32 {
    Mut Var input = 20;
    Var cursor = Generate(Pair(input));
    Var independent = Generate(Pair(11));
    input = 71;
    If (!IteratorNext(cursor) || !IteratorNext(independent)) { Return 1; }
    If (IteratorCurrent(independent) != 11) { Return 2; }
    Var first = IteratorCurrent(cursor);
    If (!IteratorNext(cursor)) { Return 3; }
    Var last = IteratorCurrent(cursor);
    If (IteratorNext(cursor)) { Return 4; }
    Return first + last;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Iterator Function WithCleanup(value: Bool): Int32 {
    Yield 0;
    Finally { If (value) { Panic; } }
}
Function Main(): Int32 {
    Var cursor = Generate(WithCleanup(True));
    EndIteration(cursor);
    Return 42;
}
''', encoding="ascii")
    run(interpreter, "--Json", status=1, diagnostic="Panic001")
    source.write_text('''Permit Hardware;
Iterator Function WithCleanup(bits: USize): Int32 {
    Yield 1;
    Finally {
        Unsafe {
            Var target = AddressFrom(bits);
            Store(target, Load(target) + 1);
        }
    }
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    BufferWrite(storage, 0, 40);
    Var bits = Unsafe(AddressOf(Unsafe(BufferAddress(storage))));
    Var early = Generate(WithCleanup(bits));
    EndIteration(early);
    { Var natural = Generate(WithCleanup(bits)); While (IteratorNext(natural)) {} }
    Return BufferRead(storage, 0);
}
''', encoding="ascii")
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Function Main(): Int32 {
    Mut Var data = List[1, 2];
    {
        Var cursor = MutIterate(data);
        While (IteratorNext(cursor)) { IteratorWrite(cursor, IteratorCurrent(cursor) + 19); }
    }
    Var left = BorrowIterate(data);
    Var right = BorrowIterate(data);
    If (!IteratorNext(left) || !IteratorNext(right) || !IteratorNext(right)) { Return 0; }
    Var result = IteratorCurrent(left) + IteratorCurrent(right);
    EndIteration(right);
    EndIteration(left);
    data[0] = 1;
    Return result + data[0];
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Collections.{CollectionLiteral};
Function Main(): Int32 {
    Var index = 1;
    Mut Var grid: Array<Array<Int32, 2>, 2> = [[1, 2], [20, 20]];
    Var copied = grid;
    grid[index][0] += grid[0][index];
    Return grid[index][0] + copied[index][1];
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    source.write_text('''Function Update(index: Int32): Int32 {
    Mut Var values = [1, 2]; values[index] = 42; Return values[0];
}
Function Main(): Int32 { Return Update(2); }
''', encoding="ascii")
    run(interpreter, status=1)

    source.write_text('''Function Main(): Int32 {
    Var key = 1;
    Var lookup = Map { key: 19, 2: 23 };
    Return MapGet(lookup, key) + MapGet(lookup, 2);
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42
    source.write_text("Function Build(key: Int32): Int32 { Var map = Map { key: 1, 1: 2 }; "
                      "Return MapGet(map, key); } Function Main(): Int32 => Build(1);", encoding="ascii")
    run(interpreter, "--Json", status=1, diagnostic="duplicateMapKey")

    source.write_text('''Function Main(): Int32 {
    Var choices = Set { 40, 42 };
    Var reversed = Set { 42, 40 };
    If (choices == reversed && Hash(choices) == Hash(reversed) && SetContains(choices, 42)) { Return 42; }
    Return 1;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for text, diagnostic in (
        ("Function Main(): Int32 { Var data = Array<Int32, 1>(1); Return data[-1]; }", "Expression002"),
        ("Function Main(): Int32 { Var data = Array<Int32, 1>(1); Return data[1]; }", "Expression002"),
        ("Function Main(): Int32 { Var number = 1; Return number[0]; }", "Expression002"),
        ("Function Main(): Int32 { Mut Var data = [1, 2]; data[2] = 1; Return 0; }", "Expression002"),
        ("Function Main(): Int32 { Mut Var data = [1, 2]; Var loan = Ref(data); data[0] = 42; Return ReadRef(loan)[0]; }", "Borrow001"),
        ("Function Main(): Int32 { Mut Var data = 1; Var loan = Ref(data); data = 42; Return ReadRef(loan); }", "Borrow001"),
        ("Function Main(): Int32 { Var data = []; Return 0; }", "Type004"),
        ("Function Main(): Int32 { Var data: Array<UInt8, 2> = [1]; Return 0; }", "Type004"),
        ("Function Sum(values: List<Int32, 2>): Int32 => values[0]; Function Main(): Int32 => Sum([1, 2]);", "Type001"),
        ("Function Main(): Int32 { Var data = Map { 1: 40, 1: 2 }; Return 0; }", "Collection002"),
        ("Function Main(): Int32 { Var data = Map { 1: 40, False: 2 }; Return 0; }", "Type001"),
        ("Function Main(): Int32 { Var data = Set { 42, 42 }; Return 0; }", "Collection002"),
        ("Function Main(): Int32 { Var data = Set { 42 }; Return data[0]; }", "Collection001"),
        ("Function Main(): Int32 { Var data = List[]; Return 0; }", "Type004"),
        ("Function Main(): Int32 { Var data = Map {}; Return 0; }", "Collection001"),
        ("Function Main(): Int32 { Var data = Set {}; Return 0; }", "Type004"),
        ("Function Main(): Int32 { Var iterator = Iterate(1); Return 0; }", "Iteration001"),
        ("Function Main(): Int32 { Var data = [1]; Var cursor = MutIterate(data); Return 0; }", "Iteration001"),
        ("Function Main(): Int32 { Var data = [1]; Var cursor = BorrowIterate(data); IteratorWrite(cursor, 2); Return 0; }", "Iteration002"),
        ("Function Main(): Int32 { Mut Var data = [1]; Var cursor = BorrowIterate(data); data[0] = 2; Return 0; }", "Borrow001"),
        ("Function Main(): Int32 { Mut Var data = [1]; Var cursor = MutIterate(data); Return data[0]; }", "Borrow001"),
        ("Function Main(): Int32 { Var cursor = Iterate([1]); EndIteration(cursor); Return IteratorCurrent(cursor); }", "expected a live iterator"),
        ("Function Main(): Int32 { Var result = List[For (item In 1) => item]; Return 0; }", "Collection003"),
        ("LanguageProfile Kernel; Function Main(): Int32 { Var result = List[For (item In Array<Int32, 1>(1)) => item]; Return 0; }", "Syntax005"),
        ("Function Main(): Int32 { Var cursor = MapIterate([True], Function (value) => value); Return 0; }", "Iteration002"),
        ("Function Main(): Int32 { Var value = 1; value += 1; Return value; }", "Binding002"),
        ("Function Main(): Int32 { If (1 && True) { Return 1; } Return 0; }", "Expression001"),
        ("Function Main(): Int32 { Var capture = 1; Var f = Function (value) => value + capture; Return f(1); }", "unknown value"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.16 expressions and evaluation order passed")
