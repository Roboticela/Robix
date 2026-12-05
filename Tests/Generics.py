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
Function Duplicate<T: Cloneable>(value: T): T => Clone(value);
Function Transfer<T: Transferable>(value: T): T => value;
Function ShareValue<T: ThreadSafe>(value: T): T => Transfer(value);
Function Number<T = Int32>() -> Int32 Where T: Integer => 2;
Function Use<Const Number: Int32>(value: Int32): Int32 => value + Number;
Function Read(value: Readable): Int32 => value.Read();
Function Main(): Int32 {
    Var item = Box<>(Item(37));
    Var copied = Transfer(Duplicate(item.data));
    Var result = ShareValue(Keep(value: Read(copied)));
    Return Use<2 + 1>(result + Number<>());
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + extension)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    package = work / "Packages/Demo"
    package.mkdir(parents=True)
    (package / "Shapes.rx").write_text("""Package Demo.Shapes Version "1.0.0" Edition "1";
Namespace First { Struct Box<T> { Var item: T; } }
Namespace Second { Struct Box<T> { Var item: T; } }
""", encoding="ascii")
    source.write_text("""Import Demo.Shapes;
Type Number = Int;
Struct Pair<L, R> { Var left: L; Var right: R; }
Function Echo<T>(value: T): T => value;
Function Main(): Int32 {
    Var first = Demo.Shapes.First.Box<Number>(40);
    Var same = Demo.Shapes.First.Box<Int32>(first.item);
    Var second = Demo.Shapes.Second.Box<Int32>(2);
    Var paired = Pair<Int32, Bool>(Echo(same.item), True);
    Var reversed = Pair<Bool, Int32>(Echo(paired.right), second.item);
    If (reversed.left) { Return paired.left + reversed.right; }
    Return 1;
}
""", encoding="ascii")
    ir_file = work / "GenericIdentity.ll"
    run(compiler, ir_file, "--Emit", "IR")
    ir = ir_file.read_text(encoding="ascii")
    for name in ("Demo.Shapes.First.Box$1$5$Int32", "Demo.Shapes.Second.Box$1$5$Int32",
                 "Pair$2$5$Int32$4$Bool", "Pair$2$4$Bool$5$Int32"):
        assert ir.replace('"', "").count(f"%class.{name} = type") == 1, name
    assert ir.count("define ptr @Robix.Echo(ptr") == 1
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=30).returncode == 42

    for text, code in (
        ("Struct Box<T: Integer> { Var data: T; } Function Main(): Int32 { Var result = Box<Bool>(True); Return 0; }", "Generic001"),
        ("Function Keep<T>(value: T): T Where U: Integer => value;", "Generic001"),
        ("Function Keep<T = Bool>(): Int32 Where T: Integer => 1;", "Generic001"),
        ("Struct Box<T> { Var data: Box<T>; } Type Bad = Box<Int32>;", "recursive generic"),
        ("Function Choose<T>(): Int32 => 1; Function Main(): Int32 => Choose();", "Generic001"),
        ("Function Duplicate<T: Copyable>(value: T): T => Clone(value);", "Ownership004"),
        ("Struct Item { Mut Var value: Int32; } Function ShareValue<T: ThreadSafe>(value: T): T => value; "
         "Function Main(): Int32 { Var item = ShareValue(Item(42)); Return 42; }", "Generic001"),
        ("Struct Bad { Var address: Ptr; } Function Transfer<T: Transferable>(value: T): T => value; "
         "Function Main(): Int32 { Var data = Buffer(1); Var item = Transfer(Bad(Unsafe(BufferAddress(data)))); Return 42; }", "Generic001"),
        ("Class Item {} Function Duplicate<T: Cloneable>(value: T): T => Clone(value); "
         "Function Main(): Int32 { Var copy = Duplicate(Item()); Return 0; }", "Generic001"),
        ("Function Main(): Int32 { Var cell = Own(42); Var loan = BorrowCell(cell); "
         "Var copy = Clone(loan); Return 0; }", "Ownership004"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.29 generics, constraint checking, inference, and defaults passed")
