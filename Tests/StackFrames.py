"""Verify stack policy in native code and in source-level memory analysis."""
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
    emitter, compiler, interpreter = (build / (name + suffix) for name in ("EmitObject", "Robixc", "Robix"))
    command = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    frame = work / "Frame.ll"
    frame.write_text("""declare void @touch(ptr)
declare i32 @callee(i32)
define void @frame() {
    %storage = alloca [8192 x i8], align 32
    call void @touch(ptr %storage)
    ret void
}
define i32 @forward(i32 %value) {
    %result = tail call i32 @callee(i32 %value)
    ret i32 %result
}
""", encoding="ascii")
    for target in ("WindowsX64", "LinuxX64", "WindowsARM64", "LinuxARM64", "BareMetalX64", "BareMetalARM64"):
        report = json.loads(subprocess.check_output([*command, "target-layout", "--Target", target], text=True,
                                                    timeout=30))["Stack"]
        x64, windows = target.endswith("X64"), target.startswith("Windows")
        assert report["Growth"] == "Down" and report["CallAlignment"] == 16
        assert report["DebugFramePointer"] == ("RBP" if x64 else "X29")
        assert report["HomeBytes"] == (32 if target == "WindowsX64" else 0)
        assert report["HostedRedZoneBytes"] == (128 if target == "LinuxX64" else 0)
        assert report["RuntimeStackLimit"] == ("Startup" if target.startswith("BareMetal") else "Platform")
        assembly = work / (target + ".s")
        subprocess.run([emitter, "--Assembly", frame, assembly, "None", "Generic", "--Target", target],
                       check=True, timeout=30)
        instructions = assembly.read_text(encoding="ascii").lower()
        assert "__chkstk" in instructions if windows else "__chkstk" not in instructions
        if x64:
            assert all(word in instructions for word in ("%rbp", "%rsp", "retq")), target
            assert re.search(r"(subq|andq)\s+[^\n]+%rsp", instructions), target
        else:
            assert all(word in instructions for word in ("x29", "x30", "sp", "ret")), target
            assert re.search(r"(ldp|ldr)\s+x29", instructions), target

    optimized = work / "Optimized.s"
    subprocess.run([emitter, "--Assembly", frame, optimized, "Default", "Generic", "--Target", "LinuxX64"],
                   check=True, timeout=30)
    assert re.search(r"\bjmp\s+callee", optimized.read_text(encoding="ascii"))

    source = work / "Stack.rx"
    source.write_text("""Function Calls(): Int32 {
    [Align(64)] Var area = Buffer(16);
    Unsafe {
        Var address = BufferAddress(area);
        If (AddressOf(address) % USize(64) != USize(0)) { Return 1; }
        Store(address, 42);
        Return Load(address);
    }
}
Function Main(): Int32 { Return Calls(); }
""", encoding="ascii")
    output = work / ("Stack" + suffix)
    result = subprocess.run([compiler, source, output, "--StackBudget", "4096", "--MemoryReport"],
                            capture_output=True, text=True, check=True, timeout=45)
    assert "estimated frame=" in result.stderr and "Robix.Calls" in result.stderr, result.stderr
    assert subprocess.run([output], timeout=30).returncode == 42
    assert subprocess.run([interpreter, source, "--StackBudget", "4096"], timeout=45).returncode == 42
    for tool in (compiler, interpreter):
        rejected = subprocess.run([tool, source, "--Verify", "--StackBudget", "100"],
                                  capture_output=True, text=True, timeout=30)
        assert rejected.returncode == 1 and "stack budget exceeded" in rejected.stderr, rejected.stderr
        invalid = source.read_text(encoding="ascii").replace("Calls()", "Calls(count: Int32)", 1)
        dynamic = work / "Dynamic.rx"
        dynamic.write_text(invalid.replace("Buffer(16)", "Buffer(count)").replace("Return Calls();", "Return Calls(16);"),
                           encoding="ascii")
        rejected = subprocess.run([tool, dynamic, "--Verify"], capture_output=True, text=True, timeout=30)
        assert rejected.returncode == 1 and "compile-time Int32" in rejected.stderr, rejected.stderr
        escape = work / "Escape.rx"
        escape.write_text("""Function Escape(): Ptr? {
    Var area = Buffer(1);
    Var borrowed = Unsafe(BufferAddress(area));
    Return Some(borrowed);
}
Function Main(): Int32 { Return 0; }
""", encoding="ascii")
        rejected = subprocess.run([tool, escape, "--Verify"], capture_output=True, text=True, timeout=30)
        assert rejected.returncode == 1 and "Pointer004" in rejected.stderr, rejected.stderr

    startup = work / "Startup.s"
    startup.write_text(""".bss
.p2align 4
stack_bottom:
.skip 8192
stack_top:
.text
.globl _start
_start:
    leaq stack_top(%rip), %rsp
    call on_stack
    movl %eax, %edi
    movl $60, %eax
    syscall
on_stack:
    leaq 8(%rsp), %rax
    andl $15, %eax
    jne failed
    leaq stack_bottom(%rip), %rax
    cmpq %rax, %rsp
    jb failed
    movl $42, %eax
    retq
failed:
    movl $1, %eax
    retq
.section .note.GNU-stack,"",@progbits
""", encoding="ascii")
    image = work / "Startup.elf"
    subprocess.run([*command, "compile", startup, image, "--TrustedAssembly", "--Target", "LinuxX64",
                    "--EntryPoint", "_start"], check=True, timeout=30)
    listing = subprocess.check_output(["llvm-objdump", "-d", image], text=True, timeout=30)
    assert re.search(r"lea[q]?\s+[^(]+\(%rip\), %rsp", listing) and "<on_stack>" in listing
    if platform.system() == "Linux" and platform.machine().lower() in {"amd64", "x86_64"}:
        assert subprocess.run([image], timeout=30).returncode == 42

    interrupt = work / "Interrupt.rx"
    interrupt.write_text("Permit Hardware; Interrupt Function Tick(frame: Ptr): Void { Return; }", encoding="ascii")
    interrupt_ir = work / "Interrupt.ll"
    seed = build / ("Seed" + suffix)
    rejected = subprocess.run([seed, "--Library", "--Freestanding", "--AbiTarget", "LinuxARM64", interrupt,
                               interrupt_ir], capture_output=True, text=True, timeout=30)
    assert rejected.returncode == 1 and "Interrupt requires an x86-64 target" in rejected.stderr
    if platform.machine().lower() in {"amd64", "x86_64"}:
        subprocess.run([seed, "--Library", "--Freestanding", interrupt, interrupt_ir], check=True, timeout=30)
        lowered = interrupt_ir.read_text(encoding="ascii")
        assert "x86_intrcc" in lowered and "noimplicitfloat noredzone nounwind" in lowered
        interrupt_asm = work / "Interrupt.s"
        subprocess.run([emitter, "--Assembly", interrupt_ir, interrupt_asm, "--Target", "BareMetalX64"],
                       check=True, timeout=30)
        assert "iretq" in interrupt_asm.read_text(encoding="ascii").lower()


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Stack frames, guard probing, aligned storage and memory budgets verified.")
