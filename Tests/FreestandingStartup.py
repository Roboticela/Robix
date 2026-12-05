"""Build board-defined x64 and ARM64 images without a hosted runtime."""
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Targets


LINKER = """ENTRY(BoardEntry)
MEMORY {
  ROM (rx) : ORIGIN = 0x10000, LENGTH = 64K
  RAM (rw) : ORIGIN = 0x20000, LENGTH = 64K
}
PHDRS { rom PT_LOAD FLAGS(5); ram PT_LOAD FLAGS(6); }
SECTIONS {
  .vectors : ALIGN(2048) { KEEP(*(.vectors)) } > ROM :rom
  .text : { *(.text.start) *(.text*) } > ROM :rom
  .rodata : { *(.rodata*) } > ROM :rom
  .data : { DataStart = .; *(.data*) DataEnd = .; } > RAM AT> ROM :ram
  DataLoad = LOADADDR(.data);
  .bss (NOLOAD) : { BssStart = .; *(.bss*) BssEnd = .; } > RAM :ram
  StackTop = ORIGIN(RAM) + LENGTH(RAM);
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
"""

STARTUP = {
    "BareMetalX64": """  leaq StackTop(%rip), %rsp
  andq $-16, %rsp
  cld
  call BoardInitialize
  call Robix.Start
BoardHalt:
  ud2
""",
    "BareMetalARM64": """  adrp x0, StackTop
  add x0, x0, :lo12:StackTop
  mov sp, x0
  bl BoardInitialize
  bl Robix.Start
BoardHalt:
  brk #0
""",
}

BOARD = """#include "FreestandingStartup.h"
#include <stdint.h>
extern unsigned char DataStart[], DataEnd[], DataLoad[], BssStart[], BssEnd[];
volatile uint32_t Initialized = 40;
volatile uint32_t Zeroed;
volatile uint32_t Released;
static uint32_t Cell;
static uint32_t Available;
const volatile uint32_t ReadOnly = 2;
void BoardInitialize(void) {
    rx_freestanding_copy(DataStart, DataLoad, (uintptr_t)DataEnd - (uintptr_t)DataStart);
    rx_freestanding_zero(BssStart, (uintptr_t)BssEnd - (uintptr_t)BssStart);
    Available = 1;
}
void *rx_Reserve(size_t size) {
    if (size != sizeof(Cell) || !Available) return 0;
    Available = 0;
    return &Cell;
}
void rx_Dispose(void *address) { if (address == &Cell) Released = 1; }
int rx_BoardValue(void) { return Zeroed == 0 ? Initialized + ReadOnly : 3; }
"""

PROGRAM = """Extern Function Reserve(bytes: USize): Ptr?;
Extern Function Dispose(address: Ptr): Void;
Extern Function BoardValue(): Int32;
Allocator Board = Reserve, Dispose;
Function Start(): Int32 {
    Var cell = OwnWith(Board, Unsafe(BoardValue()));
    Return ReadCell(cell);
}
"""


def verify(build, work):
    work.mkdir()
    compiler = build / ("Robixc.exe" if os.name == "nt" else "Robixc")
    interpreter = build / ("Robix.exe" if os.name == "nt" else "Robix")
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    def write(name, contents):
        file = work / name
        file.write_text(contents, encoding="ascii")
        return file

    source = write("Board.rx", PROGRAM)
    board = write("Platform.c", BOARD)
    script = write("Layout.ld", LINKER)
    for target, instructions in STARTUP.items():
        descriptor = Targets.identify(target)
        startup = write(target + ".s", """.section .vectors,"a"
.quad BoardEntry
.section .text.start,"ax"
.globl BoardEntry, BoardHalt
BoardEntry:
""" + instructions)
        provider = work / (target + ".o")
        run("clang", "-target", descriptor.triple, "-ffreestanding", "-fno-stack-protector", "-fno-builtin",
            "-I", ROOT / "Native/Include", "-c", board, "-o", provider)
        flags = ("--Runtime", "Freestanding", "--Target", target, "--EntryPoint", "BoardEntry",
                 "--LinkerScript", script, "--StartupAssembly", startup, "--StartupObject", provider,
                 "--TrustedAssembly", "--Allocator", "External")
        elf = work / (target + ".elf")
        run(*cli, "compile", source, elf, "--LinkMap", *flags)
        header = run("llvm-readobj", "--file-headers", "--program-headers", "--sections", elf).stdout
        assert ("EM_X86_64" if target == "BareMetalX64" else "EM_AARCH64") in header
        assert ".vectors" in header and "SHT_NOBITS" in header and "PT_INTERP" not in header
        names = run("llvm-nm", "--undefined-only", elf).stdout
        assert not names.strip(), names
        assert "rx_RobixExit" not in run("llvm-nm", elf).stdout
        assert "BoardEntry" in elf.with_suffix(".elf.map").read_text()
        entry, sections = Targets.freestanding_elf(elf.read_bytes())
        assert 0x10000 < entry < 0x20000 and all(address < 0x20000 for address, _ in sections)
        assert any(address == 0x10000 and payload == entry.to_bytes(8, "little") for address, payload in sections)
        assert any(payload == b"\x28\0\0\0" for _, payload in sections)
        raw, image = work / (target + ".bin"), work / (target + ".img")
        run(*cli, "compile", source, raw, "--Emit", "raw", *flags)
        assert raw.read_bytes()[:8] == entry.to_bytes(8, "little")
        run(*cli, "compile", source, image, "--Emit", "image", "--ImageFormat", "IntelHex", *flags)
        records = [bytes.fromhex(line[1:]) for line in image.read_text().splitlines()]
        assert all(sum(record) % 256 == 0 and record[0] == len(record) - 5 for record in records)
        assert records[-2][3:-1] == b"\x05" + entry.to_bytes(4, "big") and records[-1][3] == 1
        native = work / (target + "-Native.elf")
        run(compiler, source, native, *flags)
        assert not run("llvm-nm", "--undefined-only", native).stdout.strip()
        native_raw = work / (target + "-Native.bin")
        run(compiler, source, native_raw, "--Emit", "Raw", *flags)
        assert native_raw.read_bytes()[:8] == entry.to_bytes(8, "little")
        ir = work / (target + ".ll")
        run(compiler, source, ir, "--Target", target, "--Freestanding", "--Emit", "IR", "--Allocator", "External")
        assert "freestanding modules require native execution" in run(
            interpreter, ir, "--RunIR", "--TrustIR", status=1).stderr

    fault = write("Fault.rx", """Function OnPanic(status: Int32): Void { Return; }
Function OnMemory(status: Int32): Void { Return; }
PanicHandler OnPanic;
MemoryFailureHandler OnMemory;
Function Fail(): Int32 { Panic; }
Function Bounds(index: Int32): Int32 {
    Var buffer = Buffer(2);
    Return BufferRead(buffer, index);
}
""")
    ir = work / "Fault.ll"
    run(compiler, fault, ir, "--Freestanding", "--Emit", "IR")
    lowered = ir.read_text()
    assert "call void @Robix.OnPanic(i32 6)" in lowered
    assert "call void @Robix.OnMemory(i32 5)" in lowered
    assert "call void @robix.abort.panic()" in lowered and "call void @robix.abort.memory()" in lowered

    hosted = write("Console.rx", 'Function Start(): Int32 { Return WriteStandardText(String("no")); }')
    assert "Startup001" in run(compiler, hosted, "--Verify", "--Freestanding", status=1).stderr
    allocation = write("Allocate.rx", "Function Start(): Int32 { Var cell = Own(42); Return ReadCell(cell); }")
    assert "hosted allocation in freestanding profile" in run(compiler, allocation, "--Verify", "--Freestanding", status=1).stderr
    throwing = write("Throws.rx", """Enum Failure { Broken }
Function Start(): Int32 Throws Failure { Throw Failure.Broken; }
""")
    assert "Throws requires a hosted" in run(compiler, throwing, "--Verify", "--Freestanding", status=1).stderr
    disabled = run(compiler, source, "--Verify", "--Target", "BareMetalX64", status=1)
    assert "Target002" in disabled.stderr

    invalid = write("BadVectors.s", (work / "BareMetalX64.s").read_text().replace('.vectors,"a"', '.vectors,"aw"'))
    bad = work / "Invalid.elf"
    denied = run(*cli, "compile", source, bad, "--Runtime", "Freestanding", "--Target", "BareMetalX64",
                 "--Allocator", "External", "--EntryPoint", "BoardEntry", "--StartupAssembly", invalid,
                 "--TrustedAssembly", "--StartupObject", work / "BareMetalX64.o", "--LinkerScript", script, status=1)
    assert ".vectors must be aligned and read-only" in denied.stderr and not bad.exists()
    denied = run(compiler, source, bad, "--Runtime", "Freestanding", "--Target", "BareMetalX64",
                 "--Allocator", "External", "--EntryPoint", "BoardEntry", "--StartupAssembly", invalid,
                 "--TrustedAssembly", "--StartupObject", work / "BareMetalX64.o", "--LinkerScript", script, status=1)
    assert "Artifact001" in denied.stderr and not bad.exists()

    dynamic = write("Dynamic.s", """.section .interp,"a"
.asciz "/example-loader"
.text
.globl Boot
Boot:
  ud2
""")
    hosted_script = write("Dynamic.ld", """PHDRS { text PT_LOAD FLAGS(5); interpreter PT_INTERP; }
SECTIONS {
  . = 0x10000;
  .interp : { *(.interp) } :text :interpreter
  .text : { *(.text) } :text
}
""")
    denied = run(*cli, "compile", dynamic, bad, "--Runtime", "Freestanding", "--Target", "BareMetalX64",
                 "--EntryPoint", "Boot", "--TrustedAssembly", "--LinkerScript", hosted_script, status=1)
    assert "cannot require a dynamic loader" in denied.stderr and not bad.exists()

    manifest = write("Board.rxp", """Project Board {
        Category = "Bedrock"; Kind = "Firmware"; DefaultTarget = "BareMetalX64";
        Entry = "Board.rx"; Allocator = "External"; EntryPoint = "BoardEntry";
        LinkerScript = "Layout.ld"; StartupAssembly = "BareMetalX64.s"; StartupObject = "BareMetalX64.o";
        Artifact Flash { Entry = "Board.rx"; Emit = "Image"; ImageFormat = "IntelHex"; }
    }""")
    assert "--TrustBuild" in run(*cli, "build", manifest, status=1).stderr
    run(*cli, "build", manifest, "--TrustBuild", manifest)
    packed, = (work / "Build").rglob("Flash.img")
    assert packed.read_bytes() == (work / "BareMetalX64.img").read_bytes()
    foundations = json.loads(run(*cli, "new", "--Templates").stdout)["Bedrock"]
    assert len(foundations) == 6
    assert all(item["Foundation"]["Runtime"] == "Freestanding" and
               not item["Foundation"]["PlatformLibraries"] for item in foundations.values())
    print("Freestanding startup, memory placement and image packaging verified.")


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
