"""Verify that resetting a bounded group retains capacity and retires tickets."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Reset.rx"
    output = work / ("Reset" + suffix)

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=35)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    program = """Function Main(): Int32 {
    Var group = Arena(1);
    Var reserved = GroupReservedBytes(group);
    Var before = GroupAdd(group, 1);
    If (GroupLiveBytes(group) != UInt64(4)) { Return 2; }
    GroupReset(group);
    If (GroupLiveBytes(group) != UInt64(0)) { Return 3; }
    If (GroupReservedBytes(group) != reserved) { Return 4; }
    Var after = GroupAdd(group, 42);
    Return GroupRead(group, after);
}
"""
    source.write_text(program, encoding="ascii")
    run(interpreter, source, "--StrictGrowth", status=42)
    run(compiler, source, output, "--StrictGrowth")
    run(output, status=42)

    source.write_text(program.replace("GroupRead(group, after)", "GroupRead(group, before)"), encoding="ascii")
    run(interpreter, source, status=1)

    source.write_text("Function Main(): Int32 { Var queue = Queue(1); GroupReset(queue); Return 0; }", encoding="ascii")
    assert "expected a live group" in run(compiler, source, "--Verify", status=1).stderr

    source.write_text('''Function Main(): Int32 {
    Var pool = Pool(2);
    If (GroupPeakLiveBytes(pool) != UInt64(0)) { Return 1; }
    Var old = GroupAdd(pool, 10);
    Var new = GroupAdd(pool, 12);
    If (!GroupRemove(pool, old)) { Return 2; }
    GroupReset(pool);
    If (GroupLiveBytes(pool) != UInt64(0) || GroupPeakLiveBytes(pool) != UInt64(8)) { Return 3; }
    Var cache = Cache(1);
    Var evicted = GroupAdd(cache, 1);
    Var retained = GroupAdd(cache, 2);
    If (GroupPeakLiveBytes(cache) != UInt64(4) || GroupLiveBytes(cache) != UInt64(4)) { Return 4; }
    Var queue = Queue(2);
    Var beforeOffers = GroupRetentionMark(queue);
    If (!QueueOffer(queue, 20) || !QueueOffer(queue, 22) || QueueOffer(queue, 9)) { Return 5; }
    If (GroupNetRetainedBytes(queue, beforeOffers) != Int64(8)) { Return 9; }
    Var beforeTake = GroupRetentionMark(queue);
    Var head = QueueTake(queue);
    If (GroupPeakLiveBytes(queue) != UInt64(8) || GroupLiveBytes(queue) != UInt64(4)) { Return 6; }
    If (GroupNetRetainedBytes(queue, beforeTake) != Int64(-4)) { Return 10; }
    Mut Var remaining = 2;
    While (remaining > 0) {
        Var before = GroupRetentionMark(cache);
        Var replacement = GroupAdd(cache, remaining);
        If (GroupNetRetainedBytes(cache, before) != Int64(0)) { Return 11; }
        remaining -= 1;
    }
    Var stack = OwnedStack(1);
    Var baseline = GroupReservedBytes(stack);
    Var cell = Own(QueueTake(queue));
    PushOwned(stack, Move(cell));
    If (GroupReservedBytes(stack) != baseline + UInt64(4)) { Return 7; }
    Var recovered = PopOwned(stack);
    If (GroupLiveBytes(stack) != UInt64(0) || GroupPeakLiveBytes(stack) != UInt64(4)) { Return 8; }
    Return head + ReadCell(recovered);
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)

    source.write_text('''Function Main(): Int32 {
    Var first = Arena(1); Var second = Arena(1);
    Var mark = GroupRetentionMark(first);
    Var change = GroupNetRetainedBytes(second, mark);
    Return 0;
}
''', encoding="ascii")
    for tool in compiler, interpreter:
        assert "[Growth001]" in run(tool, source, "--Verify", status=1).stderr

    bounded = '''Const LIMIT = 2 + 2;
Function AllocateGroup(requested: Int32): Int32 {
    Var group = Arena(requested, LIMIT);
    Var slot = GroupAdd(group, 42);
    Return GroupRead(group, slot);
}
Function Main(): Int32 { Return AllocateGroup(4); }
'''
    source.write_text(bounded, encoding="ascii")
    run(interpreter, source, "--StrictGrowth", status=42)
    report = run(compiler, source, output, "--MemoryReport")
    assert "collection capacity <= 4 elements" in report.stdout + report.stderr
    run(output, status=42)
    source.write_text(bounded.replace("AllocateGroup(4)", "AllocateGroup(5)"), encoding="ascii")
    assert "capacityBound" in run(interpreter, source, "--Json", status=1).stderr
    for initializer in ("Arena(5, 4)", "OwnedStack(1, 0)"):
        source.write_text(f"Function Main(): Int32 {{ Var group = {initializer}; Return 0; }}", encoding="ascii")
        for tool in compiler, interpreter:
            assert "[Growth002]" in run(tool, source, "--Verify", status=1).stderr

    source.write_text('''Struct Inner { Var count: Int32; }
Class LayoutOnly { Var nested: Inner; Var address: Ptr; }
Class Owner {
    Var nested: Inner;
    Private Var address: Owned Int32;
    Constructor(value: Int32) { Return Fields(Inner(2), value); }
    Destructor() { Return; }
    Function Read(): Int32 { Return nested.count + ReadCell(address); }
}
Function Main(): Int32 {
    If (ObjectStorageBytes(Owner) != SizeOf(LayoutOnly) + USize(4)) { Return 1; }
    If (ObjectStorageBytes(LayoutOnly) != SizeOf(LayoutOnly)) { Return 2; }
    Var owner = Owner(40);
    Return owner.Read();
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, output)
    run(output, status=42)
    owned_source = source.read_text(encoding="ascii")
    source.write_text(owned_source.replace("Return owner.Read();", "Var duplicate = Copy(owner); Return duplicate.Read();"),
                      encoding="ascii")
    for tool in compiler, interpreter:
        assert "[Ownership003]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text("Function Main(): Int32 { Var bytes = ObjectStorageBytes(Int32); Return 0; }", encoding="ascii")
    for tool in compiler, interpreter:
        assert "[Growth003]" in run(tool, source, "--Verify", status=1).stderr

    source.write_text('''Function Main(): Int32 {
    Var unused = Own(1);
    Var reserved = Arena(4);
    Var used = Own(42);
    If (True) { Return ReadCell(used); }
    Return 0;
}
''', encoding="ascii")
    for tool in compiler, interpreter:
        warning = run(tool, source, "--Verify").stderr
        assert warning.count("[Growth004]") == 2 and "'used' retains storage" not in warning, warning

    trusted = '''Unsafe Extern Function InspectNative(): Int32;
GrowthRisk InspectNative = NativeHandle;
MemoryEffect InspectNative = TrustedBounded, 4096;
Function Main(): Int32 { Return Unsafe(InspectNative()); }
'''
    for tool in compiler, interpreter:
        source.write_text(trusted, encoding="ascii")
        result = run(tool, source, "--Verify", "--StrictGrowth", "--MemoryReport")
        assert "trusted external growth through rx_InspectNative <= 4096 bytes" in result.stdout + result.stderr
        source.write_text(trusted.replace("MemoryEffect InspectNative = TrustedBounded, 4096;\n", ""), encoding="ascii")
        assert "unresolved NativeHandle growth" in run(tool, source, "--Verify", "--StrictGrowth", status=1).stderr
        source.write_text(trusted + "MemoryEffect Main = NoAllocation;\n", encoding="ascii")
        assert "cannot verify call" in run(tool, source, "--Verify", "--StrictGrowth", status=1).stderr
        source.write_text(trusted.replace("Unsafe Extern", "Extern"), encoding="ascii")
        assert "[Growth005]" in run(tool, source, "--Verify", "--StrictGrowth", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.34 group reset and retention checks passed")
