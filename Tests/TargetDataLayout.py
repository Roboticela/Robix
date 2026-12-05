"""Compare Robix layout queries with LLVM's selected target layout."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    host = "WindowsX64" if os.name == "nt" else "LinuxX64"

    def output(*args):
        return json.loads(subprocess.check_output([*cli, "target-layout", *args], text=True, timeout=45))

    for target in ("WindowsX64", "WindowsARM64", "LinuxX64", "LinuxARM64", "BareMetalX64", "BareMetalARM64"):
        report = output("--Target", target)
        types = report["Types"]
        assert report["Endianness"] == "Little" and report["MaximumExplicitAlignment"] == 4096
        assert report["AddressSpaces"] == {
            space: {"Size": 8, "Alignment": 8, "Width": 64, "NullBits": 0, "RequiresHardware": space == "1"}
            for space in ("0", "1")
        }
        assert types["Ptr"] == types["PtrSpace1"] == {"Size": 8, "Alignment": 8}
        assert types["ISize"] == types["USize"] == types["Ptr"]
        assert types["Int"] == types["Int32"] == types["UInt32"] == types["UInt"]
        assert types["Byte"] == types["UInt8"] == types["Int8"]
        assert types["Int128"] == types["UInt128"] and types["Int128"]["Size"] == 16
        assert report["ReservedPrimitives"] == ["Int128", "UInt128", "Float16"]
        for name, bytes_ in (("Int8", 1), ("Int16", 2), ("Int32", 4), ("Int64", 8),
                             ("Bool", 1), ("Char", 4), ("Float16", 2), ("Float32", 4), ("Float64", 8)):
            assert types[name] == {"Size": bytes_, "Alignment": bytes_}, (target, name, types)

    query = work / "Aggregates.ll"
    query.write_text("""%Item = type { i8, i32, i8 }
@aggregate = external global %Item
@array = external global [3 x %Item]
@packed = external global <{ i8, i32, i8 }>
@empty = external global {}
""", encoding="ascii")
    ordinary, array, packed, empty = output("--Input", query)["Types"]
    assert ordinary == {"Size": 12, "Alignment": 4, "Offsets": [0, 4, 8]}
    assert array == {"Size": 36, "Alignment": 4, "Stride": 12}
    assert packed == {"Size": 6, "Alignment": 1, "Offsets": [0, 1, 5]}
    assert empty == {"Size": 0, "Alignment": 1, "Offsets": []}
    assert output()["Target"] == host

    replacement = work / "CurrentLayouts.ll"
    baseline = query.read_text(encoding="ascii")
    replacement.write_text(baseline + "@extra = external global i64\n", encoding="ascii")
    compatible = output("--Input", replacement, "--VerifyAgainst", query)
    assert len(compatible["Contracts"]) == 5
    replacement.write_text(baseline.replace("i8, i32, i8", "i8, float, i8", 1), encoding="ascii")
    invalid = subprocess.run([*cli, "target-layout", "--Input", replacement, "--VerifyAgainst", query],
                             capture_output=True, text=True, timeout=45)
    assert invalid.returncode == 1 and "Layout003: incompatible storage for aggregate, array" in invalid.stderr

    reference = work / "SequentialLayout.c"
    reference.write_text(f"""#include <stddef.h>
struct Item {{ signed char first; int number; signed char last; }};
struct Nested {{ unsigned char tag; struct Item item; }};
struct ArrayFields {{ struct Item items[3]; unsigned short total; }};
union Overlay {{ unsigned long long word; unsigned char bytes[9]; }};
struct TaggedOverlay {{ unsigned char tag; union Overlay storage; }};
struct BitFields {{ unsigned int low : 3; unsigned int high : 5; }};
const struct BitFields PortBits = {{2, 5}};
#pragma pack(push, 1)
struct Compact {{ signed char first; int number; signed char last; }};
#pragma pack(pop)
_Static_assert(sizeof(struct Item) == {ordinary["Size"]}, "sequential size");
_Static_assert(_Alignof(struct Item) == {ordinary["Alignment"]}, "sequential alignment");
_Static_assert(offsetof(struct Item, number) == {ordinary["Offsets"][1]}, "sequential offset");
_Static_assert(sizeof(struct Compact) == {packed["Size"]}, "packed size");
_Static_assert(_Alignof(struct Compact) == {packed["Alignment"]}, "packed alignment");
_Static_assert(offsetof(struct Compact, number) == {packed["Offsets"][1]}, "packed offset");
_Static_assert(offsetof(struct Nested, item) == 4 && sizeof(struct Nested) == 16, "nested item");
_Static_assert(offsetof(struct ArrayFields, total) == 36 && sizeof(struct ArrayFields) == 40, "array stride");
_Static_assert(sizeof(union Overlay) == 16 && _Alignof(union Overlay) == 8, "union extent");
_Static_assert(offsetof(union Overlay, word) == 0 && offsetof(union Overlay, bytes) == 0, "overlay");
_Static_assert(offsetof(struct TaggedOverlay, storage) == 8 && sizeof(struct TaggedOverlay) == 24, "embedded union");
_Static_assert(sizeof(struct BitFields) == 4, "bitfield storage");
""", encoding="ascii")
    for triple in ("x86_64-pc-windows-msvc", "aarch64-pc-windows-msvc", "x86_64-unknown-linux-gnu",
                   "aarch64-unknown-linux-gnu"):
        layout = subprocess.check_output(
            ["clang", "-target", triple, "-std=c11", "-ffreestanding", "-S", "-emit-llvm", reference, "-o", "-"],
            text=True, timeout=30)
        bit_fields = next(line for line in layout.splitlines() if line.startswith("@PortBits = "))
        assert re.search(r"\bi(?:8|32) 42\b", bit_fields), (triple, bit_fields)

    source = work / "LayoutProbe.rx"
    source.write_text(f"""Import Robix.Memory;
Struct Item {{ Var first: Int8; Var number: Int32; Var last: Int8; }}
Packed Struct Compact {{ Var first: Int8; Var number: Int32; Var last: Int8; }}
Struct Empty {{}}
Struct Nested {{ Var tag: UInt8; Var item: Item; }}
Struct ArrayFields {{ Var items: Array<Item, 3>; Var total: UInt16; }}
NativeUnion Overlay {{ Var word: UInt64; Var bytes: Array<UInt8, 9>; }}
Struct TaggedOverlay {{ Var tag: UInt8; Var storage: Overlay; }}
Struct DeclaredOrder {{ Var zebra: UInt8; Var alpha: UInt32; Var middle: UInt16; }}
Record RecordOrder(zebra: UInt8, alpha: UInt32, middle: UInt16);
Class Plain {{ Var tag: UInt8; Var number: UInt32; }}
StaticAssert((SizeOf(Item) == USize(12)) & (AlignOf(Item) == USize(4)), "sequential layout");
StaticAssert((OffsetOf(Compact, number) == USize(1)) & (SizeOf(Compact) == USize(6)), "packed layout");
StaticAssert((SizeOf(ArrayFields) == USize(40)) & (OffsetOf(ArrayFields, total) == USize(36)), "nested array");
StaticAssert((AlignOf(Overlay) == USize(8)) & (SizeOf(Overlay) == USize(16)), "native union");
StaticAssert(OffsetOf(Overlay, bytes) == USize(0), "overlapping fields");
StaticAssert((SizeOf(Plain) == USize(16)) & (OffsetOf(Plain, number) == USize(4)), "class identity");
StaticAssert((SizeOf(Empty) == USize(0)) & (AlignOf(Empty) == USize(1)), "empty value");
Function Main(): Int32 {{
    If (SizeOf(Item) != USize({ordinary["Size"]}) || AlignOf(Item) != USize({ordinary["Alignment"]})) {{ Return 1; }}
    If (OffsetOf(Item, last) != USize({ordinary["Offsets"][2]})) {{ Return 2; }}
    If (SizeOf(Compact) != USize({packed["Size"]}) || AlignOf(Compact) != USize({packed["Alignment"]}) ||
        OffsetOf(Compact, number) != USize({packed["Offsets"][1]})) {{ Return 3; }}
    If (SizeOf(Empty) != USize(0) || Robix.Memory.Managed.Layout.PointerBytes() != USize(8) ||
        Robix.Memory.Managed.Layout.PointerAlignment() != USize(8)) {{ Return 4; }}
    [Align(64)] Var buffer = Buffer(1);
    Unsafe {{ If (AddressOf(BufferAddress(buffer)) % USize(64) != USize(0)) {{ Return 5; }} }}
    If (OffsetOf(DeclaredOrder, zebra) != USize(0) || OffsetOf(DeclaredOrder, alpha) != USize(4) ||
        OffsetOf(DeclaredOrder, middle) != USize(8)) {{ Return 6; }}
    Var ordered = RecordOrder(UInt8(7), UInt32(19), UInt16(43));
    If (ordered.zebra != UInt8(7) || ordered.alpha != UInt32(19) || ordered.middle != UInt16(43) ||
        OffsetOf(RecordOrder, zebra) != USize(0) || OffsetOf(RecordOrder, middle) != USize(8)) {{ Return 7; }}
    Var item = Item(Int8(1), 42, Int8(2));
    Var nested = Nested(UInt8(8), item);
    If (SizeOf(Nested) != USize(16) || OffsetOf(Nested, item) != USize(4) || nested.item.number != 42) {{ Return 8; }}
    Var array = ArrayFields(Array<Item, 3>(item, Item(Int8(3), 19, Int8(4)), item), UInt16(3));
    Var elements = array.items;
    If (SizeOf(ArrayFields) != USize(40) || OffsetOf(ArrayFields, total) != USize(36) ||
        elements[1].number != 19 || elements[2].number != 42) {{ Return 9; }}
    If (SizeOf(Overlay) != USize(16) || AlignOf(Overlay) != USize(8) ||
        OffsetOf(Overlay, word) != USize(0) || OffsetOf(Overlay, bytes) != USize(0) ||
        OffsetOf(TaggedOverlay, storage) != USize(8) || SizeOf(TaggedOverlay) != USize(24)) {{ Return 10; }}
    Var bits = WriteBits(WriteBits(UInt32(0), 0, 3, UInt32(2)), 3, 5, UInt32(5));
    If (bits != UInt32(42) || ReadBits(bits, 0, 3) != UInt32(2) || ReadBits(bits, 3, 5) != UInt32(5)) {{ Return 11; }}
    Return 0;
}}
""", encoding="ascii")
    executable = work / ("LayoutProbe.exe" if os.name == "nt" else "LayoutProbe")
    subprocess.run([*cli, "compile", source, executable], check=True, timeout=60)
    subprocess.run([executable], check=True, timeout=30)
    subprocess.run([*cli, "interpret", source], check=True, timeout=60)
    valid = source.read_text(encoding="ascii")
    source.write_text(valid.replace("ReadBits(bits, 3, 5)", "ReadBits(bits, 31, 5)"), encoding="ascii")
    for verb, args in (("compile", (executable,)), ("interpret", ())):
        result = subprocess.run([*cli, verb, source, *args], capture_output=True, text=True, timeout=60)
        assert result.returncode == 1 and "Layout002" in result.stderr, (verb, result.stderr)
    for alignment in ("0", "3", "8192", "18446744073709551616"):
        source.write_text(valid.replace("[Align(64)]", f"[Align({alignment})]"), encoding="ascii")
        for verb, args in (("compile", (executable,)), ("interpret", ())):
            result = subprocess.run([*cli, verb, source, *args], capture_output=True, text=True, timeout=60)
            assert result.returncode == 1 and "Layout001" in result.stderr, (alignment, verb, result.stderr)


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Six LLVM data layouts and native/interpreted Robix layout queries passed")
