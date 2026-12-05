"""Verify standalone dispatch and the checked inline assembly contract."""
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)

    def command(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    x64 = work / "Intel.asm"
    x64.write_text(".intel_syntax noprefix\n.text\n.globl Answer\nAnswer:\nmov eax, 42\nret\n", encoding="ascii")
    arm64 = work / "AArch64.s"
    arm64.write_text(".text\n.globl Answer\nAnswer:\nmov w0, #42\nret\n", encoding="ascii")
    for source, target, suffix, machine in (
        (x64, "WindowsX64", ".obj", "IMAGE_FILE_MACHINE_AMD64"),
        (x64, "LinuxX64", ".o", "EM_X86_64"),
        (arm64, "WindowsARM64", ".obj", "IMAGE_FILE_MACHINE_ARM64"),
        (arm64, "LinuxARM64", ".o", "EM_AARCH64"),
    ):
        output = work / (target + suffix)
        arguments = (*cli, "compile", source, output, "--Target", target, "--Emit", "object")
        assert "TrustedAssembly" in command(*arguments, status=1).stderr
        command(*arguments, "--TrustedAssembly")
        assert machine in command("llvm-readobj", "--file-headers", output).stdout
        dialect = ("--Dialect", "Intel") if source == x64 else ()
        listing = command(*cli, "disassemble", output, *dialect).stdout
        assert "Answer" in listing and "mov" in listing and "ret" in listing

    masm = work / "Microsoft.asm"
    masm.write_text(".code\nAnswer PROC\n  mov eax, 42\n  ret\nAnswer ENDP\nEND\n", encoding="ascii")
    args = (*cli, "compile", masm, work / "Microsoft.obj", "--Emit", "object", "--TrustedAssembly",
            "--Dialect", "Masm", "--Target")
    assert "Masm requires an x86 Windows target" in command(*args, "WindowsARM64", status=1).stderr
    if shutil.which("llvm-ml"):
        command(*args, "WindowsX64")
        assert "IMAGE_FILE_MACHINE_AMD64" in command("llvm-readobj", "--file-headers", work / "Microsoft.obj").stdout

    arm64.write_text(".text\nnot_an_instruction w0\n", encoding="ascii")
    rejected = command(*cli, "compile", arm64, work / "Rejected.o", "--Target", "LinuxARM64",
                       "--Emit", "object", "--TrustedAssembly", status=1)
    assert "Assembly006" in rejected.stderr and "AArch64.s:2:" in rejected.stderr
    assert not (work / "Rejected.o").exists()

    board = work / "Board.rx"
    board.write_text('Permit Hardware; Function Start(): Void { Unsafe(Asm("nop", "", NoMemory, NoOwnership)); }',
                     encoding="ascii")
    result = command(*cli, "compile", board, work / "Board.o", "--Emit", "object", "--Runtime", "Freestanding",
                     "--Target", "BareMetalARM64", status=1)
    assert "Assembly002" in result.stderr and "checked x86-64 instruction subset" in result.stderr, result.stderr

    if platform.machine().lower() not in {"amd64", "x86_64"}:
        return
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Checked.rx"
    program = """Permit Hardware;
Function Main(): Int32 {
    Var storage = Buffer(1);
    Unsafe {
        Var base = BufferAddress(storage);
        Store(base, 42);
        Return Unsafe(Asm("movl ($1), $0", "=r,r,~{memory}", ReadMemory, NoOwnership, base));
    }
}
"""
    source.write_text(program, encoding="ascii")
    executable = work / ("Checked" + suffix)
    command(compiler, source, executable)
    command(executable, status=42)
    command(interpreter, source, "--Verify")
    for instruction, constraints, effect, message in (
        ("movl ($2), $0", "=r,r,~{memory}", "ReadMemory", "undeclared operand"),
        ("movl ($1), $0", "=r,r", "NoMemory", "matching memory-effect contract"),
        ("movl ($1), $0", "=r,r,~{memory}", "WriteMemory", "matching memory-effect contract"),
        ("movl $1, %eax", "=r,r,~{memory}", "ReadMemory", "needs a valid clobber"),
        ("addl $$1, $0", "=r,r,~{memory}", "ReadMemory", "processor-flag clobber"),
        ("movl $1, $0", "=r,r,~{eax},~{rax},~{memory}", "ReadMemory", "duplicate assembly clobber"),
        ("movl 42, $0", "=r,r,~{memory}", "ReadMemory", "invalid inline assembly operand"),
    ):
        changed = program.replace("movl ($1), $0", instruction).replace("=r,r,~{memory}", constraints)
        source.write_text(changed.replace("ReadMemory", effect), encoding="ascii")
        for tool in (compiler, interpreter):
            result = command(tool, source, "--Verify", status=1)
            assert "Assembly002" in result.stderr and message in result.stderr, result.stderr
            assert "Checked.rx:7:" in result.stderr, result.stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Standalone assembler dispatch, instruction diagnostics and inline assembly contracts passed.")
