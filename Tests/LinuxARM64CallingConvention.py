"""Build a Linux AArch64 interoperability fixture with Robix and Clang."""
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
    abi = json.loads(subprocess.check_output(
        [*command, "target-layout", "--Target", "LinuxARM64", "--Arguments", kinds], text=True))["CallingConvention"]
    assert abi["Name"] == "AAPCS64" and abi["StackAlignment"] == 16
    assert [item.get("Register", item.get("EntryOffset")) for item in abi["Arguments"]] == [
        "X0", "D0", "X1", "Q1", "X2", "X3", "X4", "X5", "X6", "X7", 0, "S2", "S3", "S4", "S5", "S6", "S7", 8]
    assert {"X16", "X17", "X18", "V31"} <= set(abi["CallerSaved"])
    assert {"X19", "X29", "SP", "D8", "D15"} <= set(abi["CalleeSaved"])
    assert abi["Reserved"] == {"X30": "LinkRegister"}
    assert abi["ReturnRegisters"]["Integer"] == "X0" and abi["ReturnRegisters"]["Float64"] == "D0"
    assert abi["ReturnRegisters"]["Vector128"] == "Q0"

    c = work / "Provider.c"
    c.write_text("""#include <stdarg.h>
double mixed(long long a, double b, void *c, float d, long long e, long long f,
             long long g, long long h, long long i, long long j, long long k) {
    return a + b + (c ? -100 : 0) + d + e + f + g + h + i + j + k;
}
typedef float vector4 __attribute__((vector_size(16)));
vector4 vector_sum(vector4 left, vector4 right) { return left + right; }
typedef struct { int value; } small_record;
typedef struct { long long first; int second; } middle_record;
typedef struct { long long first, second, third; } large_record;
int records(small_record small, middle_record middle, large_record large) {
    large.first += small.value;
    return (int)(large.first + large.second + large.third + middle.first + middle.second);
}
typedef struct { float first, second; } float_pair;
typedef struct { float_pair pair; float third; } float_triple;
float_triple make_hfa(float first, float second, float third) {
    float_triple result = {{first, second}, third};
    return result;
}
float hfa_pressure(float a, float b, float c, float d, float e, float f, float g, float_triple value, float tail) {
    return a + b + c + d + e + f + g + value.pair.first + value.pair.second + value.third + tail;
}
large_record make_large(long long a, long long b, long long c, long long d,
                        long long e, long long f, long long g, long long h) {
    large_record result = {a + h, b + c + g, d + e + f};
    return result;
}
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
int invoke(int (*callback)(int), int value) {
    return callback(value);
}
""", encoding="ascii")
    cc = ["clang", "-target", "aarch64-unknown-linux-gnu", "-O2", "-ffreestanding", "-fno-stack-protector"]
    c_assembly = work / "Provider.s"
    subprocess.run([*cc, "-S", c, "-o", c_assembly], check=True, timeout=30)
    instructions = c_assembly.read_text(encoding="ascii")
    assert all(re.search(rf"\b{register}\b", instructions) for register in ("x0", "x1", "x7", "d0", "s1", "v0"))
    assert re.search(r"\[sp(?:, #0)?\]", instructions)
    provider = work / "Provider.o"
    subprocess.run([*cc, "-c", c, "-o", provider], check=True, timeout=30)

    app = work / "Application.rx"
    app.write_text("""Import Robix.Interop;
StaticAssert(SizeOf(Robix.Interop.CAbi.CLong) == USize(8), "Linux C long is 64-bit");
StaticAssert(Robix.Interop.CAbi.CChar.Min == UInt8(0), "Linux ARM64 C char is unsigned");
@ExternalName("mixed")
Extern Function Mixed(a: Int64, b: Float64, address: Ptr?, d: Float32, e: Int64, f: Int64,
                      g: Int64, h: Int64, i: Int64, j: Int64, k: Int64): Float64;
Struct Small { Var value: Int32; }
Struct Middle { Var first: Int64; Var second: Int32; }
Struct Large { Var first: Int64; Var second: Int64; Var third: Int64; }
@ExternalName("records") Extern Function Records(small: Small, middle: Middle, large: Large): Int32;
Struct FloatPair { Var first: Float32; Var second: Float32; }
Struct FloatTriple { Var pair: FloatPair; Var third: Float32; }
@ExternalName("make_hfa") Extern Function MakeHfa(first: Float32, second: Float32, third: Float32): FloatTriple;
@ExternalName("hfa_pressure")
Extern Function HfaPressure(a: Float32, b: Float32, c: Float32, d: Float32, e: Float32, f: Float32, g: Float32,
                            record: FloatTriple, tail: Float32): Float32;
@ExternalName("make_large") Extern Function MakeLarge(a: Int64, b: Int64, c: Int64, d: Int64, e: Int64,
                                                     f: Int64, g: Int64, h: Int64): Large;
@ExternalName("variadic") Extern Function VariadicSum(begin: Float64, count: Int32, ...): Float64;
@ExternalName("invoke") Extern Function Invoke(callback: Ptr, value: Int32): Int32;
Function Adjust(value: Int32): Int32 { Return value + 2; }
Function Main(): Int32 {
    Unsafe {
        Var large = Large(Int64(5), Int64(6), Int64(7));
        If (Records(Small(2), Middle(Int64(10), 12), large) != 42 || large.first != Int64(5)) { Return 2; }
        Var hfa = MakeHfa(Float32(1), Float32(2), Float32(3));
        If (HfaPressure(Float32(1), Float32(2), Float32(3), Float32(4), Float32(5), Float32(6), Float32(7),
                        hfa, Float32(8)) != Float32(42)) { Return 3; }
        Var returned = MakeLarge(Int64(1), Int64(2), Int64(3), Int64(4), Int64(5), Int64(6), Int64(7), Int64(8));
        If (returned.first != Int64(9) || returned.second != Int64(12) || returned.third != Int64(15)) {
            Return 4;
        }
        If (VariadicSum(Float64(3), 4, Float32(12), Int8(-3), Float64(20), UInt16(10)) != Float64(42)) {
            Return 5;
        }
        If (Invoke(FunctionAddress(Adjust, Cdecl), 40) != 42) { Return 6; }
        If (Mixed(Int64(1), Float64(2), Null, Float32(3), Int64(4), Int64(5), Int64(6),
                  Int64(7), Int64(8), Int64(5), Int64(1)) == Float64(42)) { Return 42; }
    }
    Return 1;
}
""", encoding="ascii")
    seed = build / ("Seed" + suffix)
    emitter = build / ("EmitObject" + suffix)
    frame = work / "Frame.ll"
    frame.write_text("""declare void @touch(ptr)
define void @frame() {
    %buffer = alloca [24 x i8], align 16
    call void @touch(ptr %buffer)
    ret void
}
""", encoding="ascii")
    frame_assembly = work / "Frame.s"
    subprocess.run([emitter, "--Assembly", frame, frame_assembly, "None", "Generic", "--Target", "LinuxARM64"],
                   check=True, timeout=30)
    prologue = frame_assembly.read_text(encoding="ascii")
    assert re.search(r"stp\s+x29, x30,", prologue) and re.search(r"(add|mov)\s+x29, sp", prologue)
    assert re.search(r"ldp\s+x29, x30,", prologue) and re.search(r"\bret\b", prologue)
    frame_object = work / "Frame.o"
    subprocess.run([emitter, frame, frame_object, "--Target", "LinuxARM64"], check=True, timeout=30)
    unwind = subprocess.check_output(["llvm-dwarfdump", "--eh-frame", frame_object], text=True, timeout=30)
    assert ".eh_frame" in unwind and "CIE" in unwind and "FDE" in unwind and "W30" in unwind
    ir = work / "Application.ll"
    subprocess.run([seed, "--Freestanding", "--AbiTarget", "LinuxARM64", app, ir], check=True, timeout=30)
    lowered = ir.read_text(encoding="ascii")
    assert 'target triple = "aarch64-unknown-linux-gnu"' in lowered
    assert "declare i32 @records(i64 %arg.small, [2 x i64] %arg.middle, ptr %arg.large)" in lowered
    assert "[3 x float] alignstack(8) %arg.record" in lowered
    assert "declare %class.FloatTriple @make_hfa(" in lowered
    assert "declare void @make_large(ptr sret(%class.Large) align 16 %foreign.result, i64 %arg.a" in lowered
    assert "call double (double, i32, ...) @variadic" in lowered
    assert re.search(r"define internal i32 @robix\.callback\.[^\s(]*Adjust\([^\n]+nounwind", lowered)
    application = work / "Application.o"
    subprocess.run([emitter, ir, application, "--Target", "LinuxARM64"], check=True, timeout=30)

    startup = work / "Start.s"
    startup.write_text(""".text
.globl _start
_start:
    bl main
    mov x8, #93
    svc #0
""", encoding="ascii")
    startup_object = work / "Start.o"
    subprocess.run(["clang", "-target", "aarch64-unknown-linux-gnu", "-c", startup, "-o", startup_object],
                   check=True, timeout=30)
    output = work / "LinuxApplication"
    subprocess.run(["ld.lld" + suffix, "-m", "aarch64linux", "--entry=_start", startup_object,
                    application, provider, "-o", output], check=True, timeout=60)
    header = subprocess.check_output(["llvm-readobj", "--file-headers", output], text=True, timeout=30)
    assert "EM_AARCH64" in header
    if platform.system() == "Linux" and platform.machine().lower() in {"arm64", "aarch64"}:
        assert subprocess.run([output], timeout=30).returncode == 42


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Linux ARM64 calls verified and linked.")
