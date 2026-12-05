"""Verify source placement, binary permissions, retention and code generation policies."""
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    windows = os.name == "nt"
    suffix = ".exe" if windows else ""
    compiler, interpreter, emitter = (build / (name + suffix) for name in ("Robixc", "Robix", "EmitObject"))
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "compile"]

    def run(*arguments, status=0):
        result = subprocess.run(arguments, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (arguments, result.stdout, result.stderr)
        return result.stdout if not status else result.stderr

    def write(name, contents):
        path = work / name
        path.write_text(contents, encoding="ascii")
        return path

    hosted = write("Hosted.rx", """NativeData ReadOnly initial: Int32 = 20;
NativeData Export Writable count: Int32 = 20;
NativeData Writable empty: Int32 = 0;
NativeData ThreadLocal scratch: Int32 = 2;
NativeData ThreadLocal zero: Int32 = 0;
Retain initial;
Retain empty;
Retain zero;
Section count = ".data.custom" Align 32;
Function Main(): Int32 {
    scratch += 1;
    empty = initial;
    count += empty + scratch + zero;
    Return count;
}
Section Main = ".text.host" Align 64;
""")
    obj = work / "Hosted.o"
    run(compiler, hosted, obj, "--Emit", "Object", "--Profile", "Debug", "--DebugInfo")
    sections = run("llvm-readobj", "--sections", "--symbols", obj)
    for section in (".text.host", ".rdata" if windows else ".rodata", ".data.custom", ".bss",
                    ".tls" if windows else ".tdata", ".debug_info"):
        assert section in sections, (section, sections)
    assert "robix.data.count" in sections and "robix.data.initial" in sections
    if windows:
        assert "IMAGE_SCN_ALIGN_32BYTES" in sections
    else:
        assert "AddressAlignment: 32" in sections and "SHT_NOBITS" in sections and ".tbss" in sections
    run(interpreter, hosted, status=43)
    host = "WindowsX64" if windows else "LinuxX64"
    program = work / ("Host" + suffix)
    for tool in ([compiler], cli):
        run(*tool, hosted, program, "--Relocation", "PIC", "--PIE", "On", "--CodeModel", "Small")
        run(emitter, "--CheckArtifact", program, "--Kind", "ExecutablePIE", "--Target", host)
        run(program, status=43)
        run(*tool, hosted, program, "--Relocation", "Static", "--PIE", "Off")
        run(emitter, "--CheckArtifact", program, "--Kind", "ExecutableFixed", "--Target", host)
        run(program, status=43)
        assert "PIE On requires" in run(*tool, hosted, program, "--Relocation", "Static", "--PIE", "On", status=1)
    library_source = write("Exported.rx", "NativeData Export ReadOnly value: Int32 = 42;")
    library = work / ("Sections.dll" if windows else "libSections.so")
    run(compiler, library_source, library, "--Emit", "Shared")
    exports = run("llvm-readobj", "--coff-exports", library) if windows else run("llvm-nm", "--dynamic", library)
    assert "robix.data.value" in exports, exports

    source = write("Board.rx", """NativeData ReadOnly retained: Int32 = 42;
NativeData Export Writable counter: Int32 = 1;
NativeData Writable cleared: Int32 = 0;
Section retained = ".rodata.keep" Align 64;
Section counter = ".data.config" Align 32;
Section cleared = ".bss.zero" Align 16;
LinkerBoundary Ram = "RamStart";
@Internal Function Keep(): Int32 { Return 7; }
Section Keep = ".text.keep" Align 64;
@Internal Function Discard(): Int32 { Return 99; }
Retain Keep;
Retain retained;
Retain cleared;
Function Start(): Ptr { Return Ram; }
""")
    script = write("Memory.ld", """ENTRY(Robix.Start)
PHDRS { rom PT_LOAD FLAGS(5); ram PT_LOAD FLAGS(6); }
SECTIONS {
    .text 0x10000 : { *(.text*) } :rom
    .rodata : { *(.rodata*) } :rom
    .data 0x30000 : AT(0x12000) { RamStart = .; *(.data*) } :ram
    .bss (NOLOAD) : { *(.bss*) } :ram
}
""")
    flags = ("--Runtime", "Freestanding", "--Target", "BareMetalX64", "--EntryPoint", "Robix.Start")
    image = work / "Board.elf"
    run(*cli, source, image, *flags, "--LinkerScript", script, "--Profile", "Release")
    symbols = run("llvm-nm", "--format=posix", image)
    for name in ("Robix.Keep", "robix.data.retained", "robix.data.cleared"):
        assert name in symbols, symbols
    assert "Robix.Discard" not in symbols
    assert re.search(r"^RamStart [A-Za-z] 30000\b", symbols, re.MULTILINE), symbols
    assert re.search(r"^robix\.data\.retained [A-Za-z] [a-f0-9]+[048c]0\b", symbols, re.MULTILINE), symbols
    headers = run("llvm-readobj", "--program-headers", image)
    assert "PhysicalAddress: 0x12000" in headers and "VirtualAddress: 0x30000" in headers, headers
    assert "PIE On requires" in run(compiler, source, image, *flags, "--PIE", "On", status=1)

    large = write("Large.rx", """NativeData Export Writable farValue: Int32 = 42;
Section farValue = ".data.far";
Function Start(): Int32 { Return farValue; }
""")
    far_script = write("Far.ld", """ENTRY(Robix.Start)
PHDRS { code PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
    .text 0x10000 : { *(.text*) } :code
    .data 0x900000000 : AT(0x20000) { *(.data*) } :data
}
""")
    run(compiler, large, image, *flags, "--LinkerScript", far_script, "--CodeModel", "Large")
    previous = image.read_bytes()
    assert "relocation" in run(compiler, large, image, *flags, "--LinkerScript", far_script,
                               "--CodeModel", "Small", status=1).lower()
    assert image.read_bytes() == previous
    assert "Large code model requires static relocation" in run(
        *cli, large, image, *flags, "--Relocation", "PIC", "--CodeModel", "Large", status=1)

    bad_script = write("WritableCode.ld", script.read_text().replace("rom PT_LOAD FLAGS(5)", "rom PT_LOAD FLAGS(7)"))
    assert "Artifact001" in run(compiler, source, image, *flags, "--LinkerScript", bad_script, status=1)
    assert image.read_bytes() == previous

    bad = write("WrongSection.rx", 'NativeData Writable value: Int32 = 1; Section value = ".text.bad";')
    assert "Incompatible native section kind" in run(compiler, bad, "--Verify", status=1)
    bad = write("Misaligned.rx", 'Function Start(): Int32 => 0; Section Start = ".boot" Align 3;')
    assert "alignment must be" in run(compiler, bad, "--Verify", status=1)
    bad = write("TLS.rx", "NativeData ThreadLocal slot: Int32 = 0;")
    assert "Thread-local data requires a hosted loader" in run(compiler, bad, "--Verify", "--Freestanding", status=1)
    tls = write("ForeignTLS.s", """.section .tdata,"awT",@progbits
.long 42
""")
    assert "Artifact001" in run(compiler, large, image, *flags, "--StartupAssembly", tls,
                                "--TrustedAssembly", status=1)
    print("Executable sections, alignment, retention, loader restrictions and placement models verified.")


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
