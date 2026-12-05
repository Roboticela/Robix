"""Check System V register allocation, native calls, and Linux ELF lowering."""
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
    command = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    kinds = ",".join(("Integer", "Float64", "Pointer", "Vector128", "Integer", "Integer", "Integer",
                      "Integer", "Integer", *("Float64",) * 6, "Vector256"))
    report = json.loads(subprocess.check_output(
        [*command, "target-layout", "--Target", "LinuxX64", "--Arguments", kinds], text=True))
    abi = report["CallingConvention"]
    assert abi["Name"] == "SysV64" and abi["HomeBytes"] == 0 and abi["StackAlignment"] == 32
    assert [item.get("Register", item.get("EntryOffset")) for item in abi["Arguments"]] == [
        "RDI", "XMM0", "RSI", "XMM1", "RDX", "RCX", "R8", "R9", 8,
        "XMM2", "XMM3", "XMM4", "XMM5", "XMM6", "XMM7", 40]
    assert {"RDI", "RSI", "RAX", "XMM15"} <= set(abi["CallerSaved"])
    assert set(abi["CalleeSaved"]) == {"RBX", "RBP", "RSP", "R12", "R13", "R14", "R15"}
    assert not (set(abi["CallerSaved"]) & set(abi["CalleeSaved"]))
    assert abi["ReturnRegisters"]["Integer"] == "RAX" and abi["ReturnRegisters"]["Vector128"] == "XMM0"
    assert abi["HostedRedZoneBytes"] == 128
    suffix = ".exe" if os.name == "nt" else ""
    emitter = build / ("EmitObject" + suffix)
    leaf = work / "Leaf.ll"
    leaf.write_text("""define i32 @leaf() {
    %storage = alloca i32, align 4
    store volatile i32 42, ptr %storage, align 4
    %value = load volatile i32, ptr %storage, align 4
    ret i32 %value
}
""", encoding="ascii")
    leaf_assembly = work / "Leaf.s"
    subprocess.run([emitter, "--Assembly", leaf, leaf_assembly, "Default", "Generic", "--Target", "LinuxX64"],
                   check=True, timeout=30)
    leaf_code = leaf_assembly.read_text(encoding="ascii")
    assert re.search(r"-\d+\(%rsp\)", leaf_code) and not re.search(r"subq\s+\$\d+, %rsp", leaf_code)
    debug_assembly = work / "DebugLeaf.s"
    subprocess.run([emitter, "--Assembly", leaf, debug_assembly, "None", "Generic", "--Target", "LinuxX64"],
                   check=True, timeout=30)
    debug_code = debug_assembly.read_text(encoding="ascii")
    assert re.search(r"pushq\s+%rbp", debug_code) and re.search(r"movq\s+%rsp, %rbp", debug_code)
    assert re.search(r"popq\s+%rbp\s+.*?(?:retq|\.cfi_def_cfa)", debug_code)
    leaf_object = work / "Leaf.o"
    subprocess.run([emitter, leaf, leaf_object, "None", "Generic", "--Target", "LinuxX64"], check=True, timeout=30)
    unwind = subprocess.check_output(["llvm-dwarfdump", "--eh-frame", leaf_object], text=True, timeout=30)
    assert ".eh_frame" in unwind and "CIE" in unwind and "FDE" in unwind
    bare = work / "Bare.s"
    subprocess.run([emitter, "--Assembly", leaf, bare, "Default", "Generic", "--Target", "BareMetalX64"],
                   check=True, timeout=30)
    bare_code = bare.read_text(encoding="ascii")
    assert not re.search(r"-\d+\(%rsp\)", bare_code)
    seed = build / ("Seed" + suffix)
    freestanding_source = work / "Freestanding.rx"
    freestanding_source.write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    freestanding_ir = work / "Freestanding.ll"
    subprocess.run([seed, "--Freestanding", freestanding_source, freestanding_ir], check=True, timeout=30)
    metadata = freestanding_ir.read_text(encoding="ascii")
    assert '!"Robix Freestanding", i32 1' in metadata
    bare_leaf = work / "FreestandingLeaf.ll"
    flags = metadata[metadata.index("!llvm.module.flags"):]
    bare_leaf.write_text(leaf.read_text(encoding="ascii") + flags, encoding="ascii")
    subprocess.run([emitter, "--Assembly", bare_leaf, bare, "Default", "Generic", "--Target", "LinuxX64"],
                   check=True, timeout=30)
    assert not re.search(r"-\d+\(%rsp\)", bare.read_text(encoding="ascii"))

    c = work / "Provider.c"
    c.write_text(r"""#include <stdarg.h>
__attribute__((sysv_abi))
double mixed(long long first, double second, long long third, float fourth, long long fifth,
             long long sixth, long long seventh, long long eighth, long long ninth) {
    return first + second + third + fourth + fifth + sixth + seventh + eighth + ninth;
}
typedef float vector4 __attribute__((vector_size(16)));
__attribute__((sysv_abi))
vector4 vector_sum(vector4 left, vector4 right) { return left + right; }
typedef struct { double value; long long offset; } mixed_record;
typedef struct { long long first, second, third; } large_record;
typedef struct __attribute__((packed)) { signed char tag; double value; } unaligned_record;
__attribute__((sysv_abi))
double aggregate(mixed_record small, large_record large, unaligned_record unaligned) {
    return small.value + small.offset + large.first + large.second + large.third + unaligned.tag + unaligned.value;
}
__attribute__((sysv_abi))
double spill(long long a, long long b, long long c, long long d, long long e, long long f,
             mixed_record record, double retained) {
    return a + b + c + d + e + f + record.value + record.offset + retained;
}
__attribute__((sysv_abi))
mixed_record make_mixed(double value, long long offset) {
    mixed_record result = {value, offset};
    return result;
}
__attribute__((sysv_abi))
large_record make_large(long long a, long long b, long long c, long long d, long long e, mixed_record record) {
    large_record result = {a + b, c + d + e, record.offset + (long long)record.value};
    return result;
}
#ifdef _WIN32
__attribute__((sysv_abi, naked))
int sum_variadic(int count, ...) {
    __asm__("cmpb $2, %al\n\tjne 1f\n\t"
            "cvttsd2si %xmm0, %eax\n\taddl %esi, %eax\n\t"
            "cvttsd2si %xmm1, %ecx\n\taddl %ecx, %eax\n\tretq\n\t1: xorl %eax, %eax\n\tretq");
}
#else
int sum_variadic(int count, ...) {
    if (count != 3) return 0;
    va_list args;
    va_start(args, count);
    double first = va_arg(args, double);
    int second = va_arg(args, int);
    double third = va_arg(args, double);
    va_end(args);
    return (int)(first + second + third);
}
#endif
typedef int (__attribute__((sysv_abi)) *sysv_callback)(int);
__attribute__((sysv_abi))
int invoke_sysv(sysv_callback callback, int value) { return callback(value); }
""", encoding="ascii")
    assembly = work / "Linux.s"
    subprocess.run(["clang", "-target", "x86_64-unknown-linux-gnu", "-O2", "-S", c, "-o", assembly],
                   check=True, timeout=30)
    instructions = assembly.read_text(encoding="ascii")
    assert all(register in instructions for register in ("%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9", "%xmm0", "%xmm1"))
    assert "8(%rsp)" in instructions and "addps" in instructions
    elf = work / "Linux.o"
    subprocess.run(["clang", "-target", "x86_64-unknown-linux-gnu", "-c", c, "-o", elf], check=True, timeout=30)
    assert "elf64-x86-64" in subprocess.check_output(["llvm-readobj", "--file-headers", elf], text=True, timeout=30)

    if platform.machine().lower() not in {"amd64", "x86_64"}:
        return
    archive = work / ("Provider.lib" if os.name == "nt" else "libProvider.a")
    obj = elf
    if os.name == "nt":
        obj = work / "Windows.obj"
        subprocess.run(["clang", "-target", "x86_64-pc-windows-msvc", "-c", c, "-o", obj], check=True, timeout=30)
    subprocess.run(["llvm-ar", "rcs", archive, obj], check=True, timeout=30)
    source = work / "Application.rx"
    source.write_text("""@NativeLibrary("ARCHIVE") @CallingConvention(SysV64) @ExternalName("mixed")
Extern Function Mixed(first: Int64, second: Float64, third: Int64, fourth: Float32,
                      fifth: Int64, sixth: Int64, seventh: Int64, eighth: Int64, ninth: Int64): Float64;
Struct MixedRecord { Var value: Float64; Var offset: Int64; }
Struct LargeRecord { Var first: Int64; Var second: Int64; Var third: Int64; }
Packed Struct UnalignedRecord { Var tag: Int8; Var value: Float64; }
@CallingConvention(SysV64) @ExternalName("aggregate")
Extern Function Aggregate(small: MixedRecord, large: LargeRecord, unaligned: UnalignedRecord): Float64;
@CallingConvention(SysV64) @ExternalName("spill")
Extern Function Spill(a: Int64, b: Int64, c: Int64, d: Int64, e: Int64, f: Int64,
                      record: MixedRecord, retained: Float64): Float64;
@CallingConvention(SysV64) @ExternalName("make_mixed")
Extern Function MakeMixed(value: Float64, offset: Int64): MixedRecord;
@CallingConvention(SysV64) @ExternalName("make_large")
Extern Function MakeLarge(a: Int64, b: Int64, c: Int64, d: Int64, e: Int64, record: MixedRecord): LargeRecord;
@CallingConvention(SysV64) @ExternalName("sum_variadic")
Extern Function SumVariadic(count: Int32, ...): Int32;
@CallingConvention(SysV64) @ExternalName("invoke_sysv")
Extern Function Invoke(callback: Ptr, value: Int32): Int32;
Function Adjust(value: Int32): Int32 { Return value + 2; }
Function Main(): Int32 {
    Unsafe {
        If (SumVariadic(3, Float32(10), Int8(-3), Float64(35)) != 42) { Return 5; }
        If (Invoke(FunctionAddress(Adjust, SysV64), 40) != 42) { Return 6; }
        Var mixed = MakeMixed(Float64(10), Int64(5));
        Var large = LargeRecord(Int64(4), Int64(8), Int64(6));
        Var returned = MakeLarge(Int64(1), Int64(2), Int64(3), Int64(4), Int64(5), mixed);
        If (returned.first != Int64(3) || returned.second != Int64(12) || returned.third != Int64(15)) {
            Return 4;
        }
        If (Aggregate(mixed, large, UnalignedRecord(Int8(3), Float64(6))) != Float64(42)) { Return 2; }
        If (Spill(Int64(1), Int64(2), Int64(3), Int64(4), Int64(5), Int64(6), mixed, Float64(6)) != Float64(42)) {
            Return 3;
        }
        If (Mixed(Int64(2), Float64(4), Int64(3), Float32(5), Int64(6), Int64(7), Int64(8), Int64(4), Int64(3))
            == Float64(42)) { Return 42; }
    }
    Return 1;
}
""".replace("ARCHIVE", archive.name), encoding="ascii")
    out = work / ("Application" + suffix)
    compiler = build / ("Robixc" + suffix)
    ir = work / "Application.ll"
    subprocess.run([compiler, source, ir, "--Emit", "IR"], check=True, timeout=60)
    lowered = ir.read_text(encoding="ascii")
    assert ("declare x86_64_sysvcc double @aggregate(double, i64, ptr byval(%class.LargeRecord) align 8, "
            "ptr byval(%class.UnalignedRecord) align 8)") in lowered
    assert "ptr byval(%class.MixedRecord) align 8, double" in lowered
    assert "declare x86_64_sysvcc { double, i64 } @make_mixed(double, i64)" in lowered
    assert ("declare x86_64_sysvcc void @make_large(ptr sret(%class.LargeRecord) align 16, i64, i64, i64, i64, i64, "
            "ptr byval(%class.MixedRecord) align 8)") in lowered
    assert "call x86_64_sysvcc i32 (i32, ...) @sum_variadic" in lowered
    assert "define internal x86_64_sysvcc i32 @robix.callback.Robix.Adjust.SysV64" in lowered
    subprocess.run([compiler, source, out], check=True, timeout=60)
    assert subprocess.run([out], timeout=30).returncode == 42

    # Link the same Robix calls against the actual Linux C object.
    source.write_text(source.read_text(encoding="ascii").replace(f'@NativeLibrary("{archive.name}") ', ''),
                      encoding="ascii")
    elf_ir = work / "LinuxApplication.ll"
    subprocess.run([seed, "--Freestanding", source, elf_ir], check=True, timeout=60)
    elf_app = work / "LinuxApplication.o"
    subprocess.run([emitter, elf_ir, elf_app, "--Target", "LinuxX64"], check=True, timeout=60)
    startup = work / "LinuxStart.s"
    startup.write_text(""".text
.globl _start
_start:
    andq $-16, %rsp
    call main
    movl %eax, %edi
    movl $60, %eax
    syscall
""", encoding="ascii")
    startup_object = work / "LinuxStart.o"
    subprocess.run(["clang", "-target", "x86_64-unknown-linux-gnu", "-c", startup, "-o", startup_object],
                   check=True, timeout=30)
    elf_image = work / "LinuxApplication"
    subprocess.run(["ld.lld" + suffix, "-m", "elf_x86_64", "--entry=_start", startup_object, elf_app, elf, "-o", elf_image],
                   check=True, timeout=60)
    assert "elf64-x86-64" in subprocess.check_output(["llvm-readobj", "--file-headers", elf_image], text=True)
    if platform.system() == "Linux":
        assert subprocess.run([elf_image], timeout=30).returncode == 42


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("System V AMD64 fixed arguments and results verified.")
