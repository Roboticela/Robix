"""Inspect Windows ARM64 C calls and link a Robix/Clang ARM64 executable."""
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    command = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    kinds = ",".join(("Integer", "Float64", "Pointer", "Vector128", *("Integer",) * 7, *("Float32",) * 7))
    report = json.loads(subprocess.check_output(
        [*command, "target-layout", "--Target", "WindowsARM64", "--Arguments", kinds], text=True))
    abi = report["CallingConvention"]
    assert abi["Name"] == "WindowsARM64" and abi["StackAlignment"] == 16
    assert [argument.get("Register", argument.get("EntryOffset")) for argument in abi["Arguments"]] == [
        "X0", "D0", "X1", "Q1", "X2", "X3", "X4", "X5", "X6", "X7", 0, "S2", "S3", "S4", "S5", "S6", "S7", 8]
    assert abi["ReturnRegisters"]["Integer"] == "X0" and abi["ReturnRegisters"]["Float64"] == "D0"
    assert abi["Reserved"]["X18"] == "Platform" and "X18" not in abi["CallerSaved"]
    assert "D8" in abi["CalleeSaved"] and "V31" in abi["CallerSaved"]
    assert abi["RequiredFeatures"] == ["FP", "AdvSIMD"] and "CRC" in abi["OptionalFeatures"]

    c = work / "Provider.c"
    c.write_text("""#include <stdarg.h>
double mixed(long long a, double b, void *c, float d, long long e, long long f,
             long long g, long long h, long long i, long long j, long long k) {
    return a + b + (c ? -100 : 0) + d + e + f + g + h + i + j + k;
}
typedef float vector4 __attribute__((vector_size(16)));
vector4 vector_sum(vector4 left, vector4 right) { return left + right; }
typedef struct { int value; } small_record;
typedef struct { long long a; int b; } middle_record;
typedef struct { long long a, b, c; } large_record;
int records(small_record small, middle_record middle, large_record large) {
    large.a += small.value;
    return (int)(large.a + large.b + large.c + middle.a + middle.b);
}
typedef struct { float x, y; } float_pair;
typedef struct { float_pair pair; float z; } float_triple;
float_triple make_hfa(float first, float second, float third) {
    float_triple result = {{first, second}, third};
    return result;
}
float hfa(float_triple value) { return value.pair.x + value.pair.y + value.z; }
double variadic(double begin, int count, ...) {
    if (count != 4) return 0;
    va_list args;
    va_start(args, count);
    double first = va_arg(args, double);
    int second = va_arg(args, int);
    double third = va_arg(args, double);
    int fourth = va_arg(args, int);
    va_end(args);
    return begin + first + second + third + fourth;
}
small_record make_small(int value) { small_record result = {value}; return result; }
middle_record make_middle(long long first, int second) { middle_record result = {first, second}; return result; }
large_record make_large(long long a, long long b, long long c, long long d,
                        long long e, long long f, long long g, long long h) {
    large_record result = {a + h, b + c + g, d + e + f};
    return result;
}
int invoke(int (*callback)(int), int value) { return callback(value); }
""", encoding="ascii")
    cc = ["clang", "-target", "aarch64-pc-windows-msvc", "-O2", "-ffreestanding", "-fno-stack-protector"]
    c_assembly = work / "Provider.s"
    subprocess.run([*cc, "-S", c, "-o", c_assembly], check=True, timeout=30)
    instructions = c_assembly.read_text(encoding="ascii")
    assert all(re.search(rf"\b{register}\b", instructions) for register in ("x0", "x1", "x7", "d0", "s1", "v0"))
    assert re.search(r"\[sp(?:, #0)?\]", instructions) and "x18" not in instructions
    provider = work / "Provider.obj"
    subprocess.run([*cc, "-c", c, "-o", provider], check=True, timeout=30)

    app = work / "Application.rx"
    app.write_text("""@ExternalName("mixed")
Extern Function Mixed(a: Int64, b: Float64, address: Ptr?, d: Float32, e: Int64, f: Int64,
                      g: Int64, h: Int64, i: Int64, j: Int64, k: Int64): Float64;
Struct Small { Var value: Int32; }
Struct Middle { Var a: Int64; Var b: Int32; }
Struct Large { Var a: Int64; Var b: Int64; Var c: Int64; }
@ExternalName("records")
Extern Function Records(small: Small, middle: Middle, large: Large): Int32;
Struct FloatPair { Var first: Float32; Var second: Float32; }
Struct FloatTriple { Var pair: FloatPair; Var third: Float32; }
@ExternalName("make_hfa")
Extern Function MakeHfa(first: Float32, second: Float32, third: Float32): FloatTriple;
@ExternalName("hfa")
Extern Function Hfa(record: FloatTriple): Float32;
@ExternalName("variadic")
Extern Function VariadicSum(begin: Float64, count: Int32, ...): Float64;
@ExternalName("invoke") Extern Function Invoke(callback: Ptr, value: Int32): Int32;
Function Adjust(value: Int32): Int32 { Return value + 2; }
@ExternalName("make_small") Extern Function MakeSmall(value: Int32): Small;
@ExternalName("make_middle") Extern Function MakeMiddle(first: Int64, second: Int32): Middle;
@ExternalName("make_large") Extern Function MakeLarge(a: Int64, b: Int64, c: Int64, d: Int64, e: Int64,
                                                     f: Int64, g: Int64, h: Int64): Large;
Function Main(): Int32 {
    Unsafe {
        Var large = Large(Int64(5), Int64(6), Int64(7));
        If (Records(Small(2), Middle(Int64(10), 12), large) != 42 || large.a != Int64(5)) { Return 2; }
        If (Hfa(MakeHfa(Float32(14), Float32(19), Float32(9))) != Float32(42)) { Return 3; }
        If (VariadicSum(Float64(3), 4, Float32(12), Int8(-3), Float64(20), UInt16(10)) != Float64(42)) {
            Return 4;
        }
        Var returned = MakeLarge(Int64(1), Int64(2), Int64(3), Int64(4), Int64(5), Int64(6), Int64(7), Int64(8));
        If (returned.a != Int64(9) || returned.b != Int64(12) || returned.c != Int64(15)) { Return 5; }
        If (Records(MakeSmall(2), MakeMiddle(Int64(10), 12), large) != 42) { Return 6; }
        If (Invoke(FunctionAddress(Adjust, Cdecl), 40) != 42) { Return 7; }
        If (Mixed(Int64(1), Float64(2), Null, Float32(3), Int64(4), Int64(5), Int64(6),
                  Int64(7), Int64(8), Int64(5), Int64(1)) == Float64(42)) { Return 42; }
    }
    Return 1;
}
""", encoding="ascii")
    ir = work / "Application.ll"
    seed = build / ("Seed" + suffix)
    emitter = build / ("EmitObject" + suffix)
    subprocess.run([seed, "--Freestanding", "--AbiTarget", "WindowsARM64", app, ir], check=True, timeout=30)
    lowered = ir.read_text(encoding="ascii")
    assert 'target triple = "aarch64-pc-windows-msvc"' in lowered
    assert "declare i32 @records(i64 %arg.small, [2 x i64] %arg.middle, ptr %arg.large)" in lowered
    assert "declare float @hfa([3 x float] %arg.record)" in lowered
    assert "declare %class.FloatTriple @make_hfa(" in lowered
    assert "call double (double, i32, ...) @variadic" in lowered
    assert "declare i32 @make_small(i32 %arg.value)" in lowered
    assert "declare [2 x i64] @make_middle(" in lowered
    assert "declare void @make_large(ptr sret(%class.Large) align 16 %foreign.result, i64 %arg.a" in lowered
    assert "define internal i32 @robix.callback.Robix.Adjust(i32 %argument) nounwind" in lowered
    probe = work / "StackProbe.ll"
    probe.write_text("""declare void @touch(ptr)
define void @probe() {
    %buffer = alloca [8192 x i8], align 16
    call void @touch(ptr %buffer)
    ret void
}
""", encoding="ascii")
    probe_object = work / "StackProbe.obj"
    subprocess.run([emitter, probe, probe_object, "None", "Generic", "--Target", "WindowsARM64"],
                   check=True, timeout=30)
    relocations = subprocess.check_output(["llvm-readobj", "--relocations", probe_object], text=True, timeout=30)
    assert "__chkstk" in relocations
    unwind = subprocess.check_output(["llvm-readobj", "--sections", "--unwind", probe_object], text=True, timeout=30)
    assert ".pdata" in unwind and ".xdata" in unwind and "RuntimeFunction" in unwind
    assert "Prologue [" in unwind and "Epilogue [" in unwind
    assert "stp x29, x30" in unwind and "ldp x29, x30" in unwind
    probe_assembly = work / "StackProbe.s"
    subprocess.run([emitter, "--Assembly", probe, probe_assembly, "None", "Generic", "--Target", "WindowsARM64"],
                   check=True, timeout=30)
    assert re.search(r"\bx15\b[^\n]*\n(?:[^\n]*\n){0,3}\s*bl\s+__chkstk",
                     probe_assembly.read_text(encoding="ascii"))
    rejected = subprocess.run([emitter, "--TargetInfo", "--Target", "WindowsARM64", "--Features", "-AdvSIMD"],
                              capture_output=True, text=True, timeout=30)
    assert rejected.returncode != 0 and "Target004" in rejected.stderr
    instruction = work / "Crc.ll"
    instruction.write_text("""declare i32 @llvm.aarch64.crc32x(i32, i64)
define i32 @crc(i32 %seed, i64 %word) {
    %result = call i32 @llvm.aarch64.crc32x(i32 %seed, i64 %word)
    ret i32 %result
}
""", encoding="ascii")
    crc_assembly = work / "Crc.s"
    subprocess.run([emitter, "--Assembly", instruction, crc_assembly, "--Target", "WindowsARM64",
                    "--Features", "+CRC"], check=True, timeout=30)
    assert "crc32x" in crc_assembly.read_text(encoding="ascii")
    obj = work / "Application.obj"
    subprocess.run([emitter, ir, obj, "--Target", "WindowsARM64"], check=True, timeout=30)
    for item in (provider, obj):
        metadata = subprocess.check_output(["llvm-readobj", "--file-headers", item], text=True, timeout=30)
        assert "IMAGE_FILE_MACHINE_ARM64" in metadata
    output = work / "Application.exe"
    subprocess.run(["lld-link" + suffix, "/nodefaultlib", "/subsystem:console", "/machine:arm64",
                    "/entry:main", f"/out:{output}", obj, provider], check=True, timeout=60)
    if platform.system() == "Windows" and platform.machine().lower() in {"aarch64", "arm64"}:
        assert subprocess.run([output], timeout=30).returncode == 42


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Windows ARM64 fixed calls verified and linked.")
