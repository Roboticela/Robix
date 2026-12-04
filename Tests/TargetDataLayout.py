"""Compare Robix layout queries with LLVM's selected target layout."""
import json
import os
from pathlib import Path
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

    source = work / "LayoutProbe.rx"
    source.write_text(f"""Import Robix.Memory;
Struct Item {{ Var first: Int8; Var number: Int32; Var last: Int8; }}
Packed Struct Compact {{ Var first: Int8; Var number: Int32; Var last: Int8; }}
Struct Empty {{}}
Function Main(): Int32 {{
    If (SizeOf(Item) != USize({ordinary["Size"]}) || AlignOf(Item) != USize({ordinary["Alignment"]})) {{ Return 1; }}
    If (OffsetOf(Item, last) != USize({ordinary["Offsets"][2]})) {{ Return 2; }}
    If (SizeOf(Compact) != USize({packed["Size"]}) || AlignOf(Compact) != USize(1)) {{ Return 3; }}
    If (SizeOf(Empty) != USize(0) || Robix.Memory.Managed.Layout.PointerBytes() != USize(8) ||
        Robix.Memory.Managed.Layout.PointerAlignment() != USize(8)) {{ Return 4; }}
    [Align(64)] Var buffer = Buffer(1);
    Unsafe {{ If (AddressOf(BufferAddress(buffer)) % USize(64) != USize(0)) {{ Return 5; }} }}
    Return 0;
}}
""", encoding="ascii")
    executable = work / ("LayoutProbe.exe" if os.name == "nt" else "LayoutProbe")
    subprocess.run([*cli, "compile", source, executable], check=True, timeout=60)
    subprocess.run([executable], check=True, timeout=30)
    subprocess.run([*cli, "interpret", source], check=True, timeout=60)
    source.write_text(source.read_text().replace("[Align(64)]", "[Align(8192)]"), encoding="ascii")
    result = subprocess.run([*cli, "compile", source, executable], capture_output=True, text=True, timeout=60)
    assert result.returncode == 1 and "Layout001" in result.stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Six LLVM data layouts and native/interpreted Robix layout queries passed")
