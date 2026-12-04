"""Exercise ownership transfers and addressable field borrows in the shared verifier."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"

    def run(tool, *args, status=0, diagnostic=None):
        result = subprocess.run([tool, source, *args], capture_output=True, text=True, timeout=35)
        assert result.returncode == status, (result.args, result.returncode, result.stdout, result.stderr)
        if diagnostic:
            assert diagnostic in result.stderr, result.stderr

    source.write_text("""Struct Pair {
    Mut Var first: Int32;
    Mut Var second: Int32;
}
Class Holder {
    Private Var slot: Owned Int32;
    Constructor(value: Owned<Int32>) { Return Fields(Move(value)); }
    Destructor() { Return; }
    Function Read(): Int32 { Return ReadCell(slot); }
}
Function Manufacture(value: Int32) -> Owned<Int32> {
    Var original: Owned<Int32> = Own(value);
    Return Move(original);
}
Function Main() -> Int32 {
    Mut Var pair = Pair(1, 2);
    Var first = Ref(pair.first);
    Var second = Ref(pair.second);
    If (SameReference(first, second)) { Return 1; }
    EndBorrow(first);
    EndBorrow(second);
    Var write: Mut Ref<Int32> = Mut Ref(pair.first);
    WriteRef(write, 40);
    EndBorrow(write);
    Var initial: Owned<Int32> = Manufacture(pair.first + pair.second);
    Var clone = CloneCell(initial);
    initial = Move(clone);
    Var holder = Holder(Move(initial));
    Return holder.Read();
}
""", encoding="ascii")
    run(interpreter, status=42)
    output = work / ("Program" + suffix)
    run(compiler, output)
    assert subprocess.run([output], timeout=35).returncode == 42

    repo = work / "Repository"
    package = repo / "Acme" / "Cells.rx"
    package.parent.mkdir(parents=True)
    package.write_text('''Package Acme.Cells Version "1.0.0" Edition "1";
Function Make(value: Int32): Owned<Int32> { Var cell = Own(value); Return Move(cell); }
Function Read(value: Ref<Int32>): Int32 { Return ReadRef(value); }
Function Consume(cell: Owned<Int32>): Int32 { Return ReadCell(cell); }
''', encoding="ascii")
    source.write_text('''Import Acme.Cells As Cells;
Function Main(): Int32 {
    Var owner = Cells.Make(40);
    Var scalar = 2;
    Var loan = Ref(scalar);
    Return Cells.Read(loan) + Cells.Consume(Move(owner));
}
''', encoding="ascii")
    run(interpreter, "--PackageRoot", repo, status=42)
    run(compiler, output, "--PackageRoot", repo)
    assert subprocess.run([output], timeout=35).returncode == 42

    source.write_text('''Function Round(): Int32 {
    Var owners = OwnedStack(2);
    Var first = Own(7);
    Var second = Own(42);
    PushOwned(owners, Move(first));
    PushOwned(owners, Move(second));
    Var last: Owned<Int32> = PopOwned(owners);
    Return ReadCell(last);
}
Function Main(): Int32 {
    Mut Var remaining = 40000;
    While (remaining > 0) {
        If (Round() != 42) { Return 2; }
        remaining -= 1;
    }
    Return 42;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=35).returncode == 42

    for body in (
        "Var stack = OwnedStack(1); Var first = Own(1); Var second = Own(2); "
        "PushOwned(stack, Move(first)); PushOwned(stack, Move(second)); Return 0;",
        "Var stack = OwnedStack(1); Var missing = PopOwned(stack); Return ReadCell(missing);",
    ):
        source.write_text(f"Function Main(): Int32 {{ {body} }}", encoding="ascii")
        run(interpreter, "--Json", status=1, diagnostic="capacity")

    source.write_text('''Function Main(): Int32 {
    Mut Var data = 1;
    Var unused = Ref(data);
    data = 2;
    Var shared = Ref(data);
    Var alias = shared;
    Var before = ReadRef(alias);
    data = 39;
    Var owner = Own(data);
    Var writer = MutBorrowCell(owner);
    Mut Var remaining = 2;
    While (remaining > 0) {
        WriteRef(writer, ReadRef(writer) + 1);
        remaining -= 1;
    }
    Var newOwner = Move(owner);
    Return ReadCell(newOwner) + before - 1;
}
''', encoding="ascii")
    run(interpreter, status=42)
    run(compiler, output)
    assert subprocess.run([output], timeout=35).returncode == 42

    for program, code in (
        ("Function Main(): Int32 { Var owner = Own(1); owner = Move(owner); Return 0; }", "Ownership003"),
        ("Function Main(): Int32 { Var owner = Own(1); Var other = Own(2); "
         "Var read = BorrowCell(owner); owner = Move(other); Return ReadRef(read); }", "Borrow001"),
        ("Function Main(): Int32 { Var owner = Own(1); Var ref = MutBorrowCell(owner); Mut Var remaining = 2; "
         "While (remaining > 0) { WriteRef(ref, remaining); WriteCell(owner, 42); remaining -= 1; } Return 0; }", "Borrow001"),
        ("Function Main(): Int32 { Var owner = Own(1); Var loan = BorrowCell(owner); Var alias = loan; "
         "Var moved = Move(owner); Return ReadRef(alias); }", "Borrow001"),
        ("Function Take(owner: Owned<Int32>): Int32 { Return ReadCell(owner); } "
         "Function Main(): Int32 { Var owner = Own(1); Var loan = MutBorrowCell(owner); "
         "WriteRef(loan, Take(Move(owner))); Return 0; }", "Borrow001"),
        ("Function Main(): Int32 { Var value = 1; Var read = Ref(value); EndBorrow(read); Return ReadRef(read); }", "Borrow002"),
        ("Function Make(): Owned<Int32> { Var manual = Allocate(1); Return Move(manual); }", "Ownership003"),
        ("Function Make(): Owned<Int32> { Var cell = Own(1); Return Move(cell); } "
         "Function Main(): Int32 { Var first = Make(); Var other = Move(first); Return ReadCell(first); }", "Ownership001"),
        ("Function Main(): Int32 { Var cell = Own(1); If (True) { Var moved = Move(cell); } Return 0; }", "cannot transfer or release an outer"),
        ("Function Consume(cell: Owned<Int32>): Int32 { Return ReadCell(cell); } "
         "Function Main(): Int32 { Var owner = Own(1); WriteCell(owner, Consume(Move(owner))); Return 0; }", "Ownership001"),
        ("Function Main(): Int32 { Var stack = OwnedStack(1); Var owner = Own(1); "
         "PushOwned(stack, Move(owner)); Return ReadCell(owner); }", "Ownership001"),
        ("Function Main(): Int32 { Var stack = OwnedStack(1); Var owner = Own(1); Var loan = BorrowCell(owner); "
         "PushOwned(stack, Move(owner)); Return ReadRef(loan); }", "Borrow001"),
        ("Function Main(): Int32 { Var stack = OwnedStack(1); Var manual = Allocate(1); "
         "PushOwned(stack, Move(manual)); Return 0; }", "Ownership003"),
    ):
        source.write_text(program, encoding="ascii")
        for tool in compiler, interpreter:
            run(tool, "--Verify", status=1, diagnostic=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.31 ownership transfers and field borrows passed")
