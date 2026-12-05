"""Exercise base-class dispatch through a copied or returned value."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Virtual.rx"
    source.write_text("""Interface Calculation { Function Compute(extra: Int32): Int32; }
Interface LeafCalculation { Function Compute(extra: Int32): Int32; }
Class Plain { Var small: UInt8; Var word: UInt32; }
Class PlainDerived: Plain { Var wide: UInt64; }
Struct PlainStorage { Var small: UInt8; Var word: UInt32; }
Abstract Class Root: Calculation {
    Mut Var count: Int32;
    Abstract Function Compute(extra: Int32): Int32;
    Function Forward(extra: Int32): Int32 { Return This.Compute(extra); }
}
Class Middle: Root {
    Var first: Int32;
    Override Function Compute(extra: Int32): Int32 { Return count + first + extra; }
    Virtual Property Total: Int32 { Return This.Compute(0); }
}
Class Leaf: Middle, LeafCalculation {
    Var second: Int32;
    Override Function Compute(extra: Int32): Int32 { Return Base.Compute(extra) + second; }
    Override Property Total: Int32 { Return This.Compute(1); }
}
Class Alternate: Root {
    Var first: Int32;
    Override Function Compute(extra: Int32): Int32 { Return count + first - extra; }
}
Function Select(useLeaf: Bool): Root {
    If (useLeaf) {
        Var leaf = Leaf(5, 10, 20);
        Var middle = leaf As Middle;
        If (middle.Total != 36) { Panic; }
        Return middle As Root;
    }
    Return Alternate(4, 6) As Root;
}
Function ThroughInterface(value: Calculation): Int32 { Return value.Compute(2); }
Function Main(): Int32 {
    Mut Var instance = Select(True);
    If (!(instance Is Leaf) || !(instance Is Middle) || !(instance Is LeafCalculation) || (instance Is Alternate)) {
        Return 6;
    }
    instance.count = 10;
    If (instance.Compute(2) != 42) { Return 1; }
    If (instance.Forward(2) != 42) { Return 2; }
    If (ThroughInterface(instance) != 42) { Return 5; }
    instance = Select(False);
    If (!(instance Is Alternate) || (instance Is Leaf) || (instance Is LeafCalculation)) { Return 7; }
    If (instance.Compute(2) != 8) { Return 3; }
    Var direct = Leaf(5, 10, 20);
    If (direct.Forward(2) != 37 || !SameObject(direct, direct As Root)) { Return 4; }
    Var first = PlainDerived(UInt8(9), UInt32(17), UInt64(42));
    Var second = PlainDerived(UInt8(9), UInt32(17), UInt64(42));
    Var base = first As Plain;
    If (!SameObject(first, base) || SameObject(first, second) ||
        base.small != UInt8(9) || base.word != UInt32(17) || first.wide != UInt64(42)) { Return 8; }
    If (OffsetOf(Plain, word) != OffsetOf(PlainDerived, word) ||
        OffsetOf(PlainDerived, wide) != USize(8) || SizeOf(Plain) != USize(16) ||
        SizeOf(PlainDerived) != USize(24) || SizeOf(PlainStorage) != USize(8)) { Return 9; }
    Return 42;
}
""", encoding="ascii")
    lowered = work / "Virtual.ll"
    subprocess.run([compiler, source, lowered, "--Emit", "IR"], check=True, timeout=60)
    ir = lowered.read_text(encoding="ascii")
    assert "%robix.virtual.Root = type" in ir
    assert "define internal i32 @robix.dispatch.Root.Compute(" in ir
    assert "switch i32" in ir
    assert "define internal i1 @robix.is.Root.Leaf(" in ir
    assert "%interface.Calculation = type { ptr, ptr }" in ir
    assert "define internal i32 @interface.Root.Compute(ptr %context, i32 %arg0)" in ir
    assert "%class.Plain = type { i8, i32, i64 }" in ir
    assert "%class.PlainDerived = type { i8, i32, i64, i64 }" in ir
    assert "%class.Root = type { i32, i64, %robix.virtual.Root }" in ir
    assert "@.object_counter = internal global i64 0, align 8" in ir
    assert "%robix.virtual.Plain = type" not in ir
    output = work / ("Virtual" + suffix)
    subprocess.run([compiler, source, output], check=True, timeout=60)
    assert subprocess.run([output], timeout=30).returncode == 42
    interpreted = subprocess.run([interpreter, source], capture_output=True, text=True, timeout=60)
    assert interpreted.returncode == 42, interpreted.stderr
    source.write_text("""Class Parent {
    Virtual Function Number(): Int32 { Return 1; }
}
Class Child: Parent {
    Var embedded: Parent;
    Override Function Number(): Int32 { Return embedded.Number(); }
}
Function Main(): Int32 {
    Var value = Child(Parent()) As Parent;
    Return value.Number();
}
""", encoding="ascii")
    for tool in (compiler, interpreter):
        invalid = subprocess.run([tool, source, "--Verify"], capture_output=True, text=True, timeout=60)
        assert invalid.returncode == 1 and "Recursive polymorphic value layout" in invalid.stderr, invalid.stderr

    source.write_text("""Struct Payload { Var small: UInt8; Var word: UInt32; }
Function Main(): Int32 {
    Var raw = Buffer(2);
    Unsafe {
        Var pointer = PointerTo(BufferAddress(raw), Payload);
        Store(pointer, Payload(UInt8(3), UInt32(42)));
        If (Load(pointer).word == UInt32(42)) { Return 42; }
    }
    Return 1;
}
""", encoding="ascii")
    subprocess.run([compiler, source, output], check=True, timeout=60)
    assert subprocess.run([output], timeout=30).returncode == 42
    interpreted = subprocess.run([interpreter, source], capture_output=True, text=True, timeout=60)
    assert interpreted.returncode == 1 and "volatile aggregate access requires native execution" in interpreted.stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Virtual dispatch retained derived behavior through base views and returns.")
