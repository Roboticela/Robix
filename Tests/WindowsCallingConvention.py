"""Verify Windows x64 scalar calls, argument locations, and the caller's home area."""
import json
from pathlib import Path
import platform
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    command = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    report = json.loads(subprocess.check_output(
        [*command, "target-layout", "--Target", "WindowsX64",
         "--Arguments", "Integer,Float64,Pointer,Float32,Integer,Float64"], text=True))
    call = report["CallingConvention"]
    assert call["Name"] == "Win64" and call["HomeBytes"] == 32 and call["StackAlignment"] == 16
    assert [item.get("Register", item.get("EntryOffset")) for item in call["Arguments"]] == [
        "RCX", "XMM1", "R8", "XMM3", 40, 48]
    assert call["ReturnRegisters"] == {"Integer": "RAX", "Pointer": "RAX", "Float32": "XMM0", "Float64": "XMM0"}
    assert {"RAX", "RCX", "XMM5"} <= set(call["CallerSaved"])
    assert {"RBX", "R12", "XMM6", "XMM15"} <= set(call["CalleeSaved"])
    assert not (set(call["CallerSaved"]) & set(call["CalleeSaved"]))

    helper = work / "Provider.c"
    helper.write_text("""#include <stdarg.h>
double mixed(long long first, double second, const int *third, float fourth,
             long long fifth, double sixth) {
    return first + second + *third + fourth + fifth + sixth;
}
typedef struct { int first, second; } pair;
typedef struct { int first, second, third; } triple;
int records(pair small, triple large) {
    large.first += small.first;
    return large.first + small.second + large.second + large.third;
}
pair make_pair(int first, int second) {
    pair result = {first, second};
    return result;
}
triple make_triple(int first, int second, int third) {
    triple result = {first, second, third};
    return result;
}
double promoted(int count, ...) {
    if (count != 5) return -1;
    va_list arguments;
    va_start(arguments, count);
    double first = va_arg(arguments, double);
    int second = va_arg(arguments, int);
    int third = va_arg(arguments, int);
    int fourth = va_arg(arguments, int);
    double fifth = va_arg(arguments, double);
    va_end(arguments);
    return first + second + third + fourth + fifth;
}
int increment(int value) { return value + 2; }
int (*choose(void))(int) { return increment; }
int invoke(int (*callback)(int), int value) { return callback(value); }
void touch(int *buffer) { buffer[2047] = 42; }
""", encoding="ascii")
    frame = work / "Frame.s"
    frame.write_text(""".text
.globl frame
frame:
  movq %rsp, %rax
  andl $15, %eax
  cmpl $8, %eax
  jne failure
  movq %rcx, 8(%rsp)
  movq %rdx, 16(%rsp)
  movq %r8, 24(%rsp)
  movq %r9, 32(%rsp)
  cmpq $5, 40(%rsp)
  jne failure
  cmpq $6, 48(%rsp)
  jne failure
  movl 8(%rsp), %eax
  addl 16(%rsp), %eax
  addl 24(%rsp), %eax
  addl 32(%rsp), %eax
  retq
failure:
  xorl %eax, %eax
  retq
""", encoding="ascii")
    provider_object, frame_object = (work / f"{name}.obj" for name in ("Provider", "Frame"))
    archive = work / "Provider.lib"
    for source, output in ((helper, provider_object), (frame, frame_object)):
        subprocess.run(["clang", "-target", "x86_64-pc-windows-msvc", "-c", source, "-o", output], check=True, timeout=30)
        metadata = subprocess.check_output(["llvm-readobj", "--file-headers", output], text=True, timeout=30)
        assert "IMAGE_FILE_MACHINE_AMD64" in metadata
    subprocess.run(["llvm-ar", "rcs", archive, provider_object, frame_object], check=True, timeout=30)

    if platform.system() != "Windows" or platform.machine().lower() not in {"amd64", "x86_64"}:
        return
    source = work / "Application.rx"
    source.write_text("""@NativeLibrary("Provider.lib") @ExternalName("mixed")
Extern Function Mixed(first: Int64, second: Float64, third: Ptr, fourth: Float32,
                      fifth: Int64, sixth: Float64): Float64;
Struct Pair { Var first: Int32; Var second: Int32; }
Struct Triple { Var first: Int32; Var second: Int32; Var third: Int32; }
@ExternalName("records")
Extern Function Records(small: Pair, large: Triple): Int32;
@ExternalName("make_pair")
Extern Function MakePair(first: Int32, second: Int32): Pair;
@ExternalName("make_triple")
Extern Function MakeTriple(first: Int32, second: Int32, third: Int32): Triple;
@ExternalName("promoted")
Extern Function Promoted(count: Int32, ...): Float64;
@ExternalName("choose") Extern Function Choose(): Ptr;
@ExternalName("increment") @CallingConvention(Win64)
Extern Function Increment(value: Int32): Int32;
@ExternalName("invoke") Extern Function Invoke(callback: Ptr, value: Int32): Int32;
Function Callback(value: Int32): Int32 { Return value + 2; }
@ExternalName("frame") @CallingConvention(Win64)
Extern Function Frame(first: Int64, second: Int64, third: Int64, fourth: Int64, fifth: Int64, sixth: Int64): Int32;
Function Main(): Int32 {
    Var buffer = Buffer(1);
    BufferWrite(buffer, 0, 3);
    Unsafe {
        If (Mixed(Int64(2), Float64(4), BufferAddress(buffer), Float32(5), Int64(6), Float64(22)) != Float64(42)) {
            Return 1;
        }
        Var large = Triple(5, 6, 7);
        If (Records(Pair(9, 15), large) != 42 || large.first != 5) { Return 2; }
        Var small = MakePair(9, 15);
        Var returned = MakeTriple(5, 6, 7);
        If (Records(small, returned) != 42 || returned.third != 7) { Return 3; }
        If (Promoted(5, Float32(12), Int8(-2), UInt16(8), True, Float64(23)) != Float64(42)) { Return 4; }
        If (CallNative(Choose(), 40) != 42 || CallNative(FunctionAddress(Increment), 40) != 42) { Return 5; }
        If (Invoke(FunctionAddress(Callback), 40) != 42) { Return 6; }
        Return Frame(Int64(9), Int64(10), Int64(11), Int64(12), Int64(5), Int64(6));
    }
}
""", encoding="ascii")
    compiler = build / "Robixc.exe"
    lowered = work / "Application.ll"
    subprocess.run([compiler, source, lowered, "--Emit", "IR"], check=True, timeout=60)
    ir = lowered.read_text(encoding="ascii")
    assert "declare i32 @records(i64, ptr)" in ir
    assert "declare i64 @make_pair(i32, i32)" in ir
    assert "declare void @make_triple(ptr sret(%class.Triple) align 16, i32, i32, i32)" in ir
    assert "call double (i32, ...) @promoted" in ir
    assert "define internal i32 @robix.callback.Robix.Callback(i32 %argument)" in ir
    assembly = work / "Application.s"
    subprocess.run([compiler, source, assembly, "--Emit", "Assembly", "--Profile", "Debug"], check=True, timeout=60)
    instructions = assembly.read_text(encoding="ascii")
    assert re.search(r"pushq\s+%rbp", instructions)
    assert re.search(r"\.seh_setframe\s+%rbp", instructions)
    assert re.search(r"popq\s+%rbp\s+retq", instructions)
    compiled_object = work / "Application.obj"
    subprocess.run([compiler, source, compiled_object, "--Emit", "Object", "--Profile", "Debug"],
                   check=True, timeout=60)
    unwind = subprocess.check_output(["llvm-readobj", "--sections", "--unwind", compiled_object], text=True, timeout=30)
    assert ".pdata" in unwind and ".xdata" in unwind
    assert "FrameRegister: RBP" in unwind and "SET_FPREG" in unwind
    output = work / "Application.exe"
    subprocess.run([compiler, source, output], check=True, timeout=60)
    assert subprocess.run([output], timeout=30).returncode == 42
    managed = work / "ManagedApplication.exe"
    subprocess.run([*command, "compile", source, managed], check=True, timeout=60)
    assert subprocess.run([managed], timeout=30).returncode == 42
    source.write_text(source.read_text(encoding="ascii").replace(
        '@ExternalName("increment") @CallingConvention(Win64)',
        '@ExternalName("increment") @CallingConvention(SysV64)'), encoding="ascii")
    wrong = subprocess.run([compiler, source, "--Verify"], capture_output=True, text=True, timeout=60)
    assert wrong.returncode == 1 and "Incompatible native function address" in wrong.stderr, wrong.stderr
    source.write_text("""@NativeLibrary("Provider.lib") @ExternalName("touch")
Extern Function Touch(address: Ptr): Void;
Function Main(): Int32 {
    Var buffer = Buffer(2048);
    Unsafe { Touch(BufferAddress(buffer)); }
    Return BufferRead(buffer, 2047);
}
""", encoding="ascii")
    subprocess.run([compiler, source, compiled_object, "--Emit", "Object", "--Profile", "Debug"],
                   check=True, timeout=60)
    relocations = subprocess.check_output(["llvm-readobj", "--relocations", compiled_object], text=True, timeout=30)
    assert "__chkstk" in relocations
    subprocess.run([compiler, source, output, "--Profile", "Debug"], check=True, timeout=60)
    assert subprocess.run([output], timeout=30).returncode == 42


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Windows x64 calling convention verified.")
