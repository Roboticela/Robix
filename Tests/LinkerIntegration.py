"""Exercise linker selection, linking inputs, layout, and publication."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Targets
from Formats import FormatError


def verify(build, work):
    work.mkdir()
    windows = os.name == "nt"
    suffix = ".exe" if windows else ""
    native = build / ("Robixc" + suffix)
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    compile_ = [*cli, "compile"]

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=75)
        assert result.returncode == status, (result.args, result.stdout, result.stderr)
        return result

    source = work / "Start.s"
    script = work / "Memory, Layout.ld"
    script.write_text("SECTIONS { . = 0x20000; .text : { *(.text) } .test : { *(.test) } }\n", encoding="ascii")
    for target in ("WindowsX64", "LinuxX64", "BareMetalX64", "BareMetalARM64"):
        descriptor = Targets.identify(target)
        win_target = descriptor.system == "Windows"
        arm = target.endswith("ARM64")
        body = ("  mov w0, #42\n  ret\n" if arm else "  movl $42, %eax\n  ret\n")
        if target == "LinuxX64":
            body = "  call Answer\n  movl %eax, %edi\n  movl $60, %eax\n  syscall\nAnswer:\n  movl $42, %eax\n  ret\n"
        source.write_text(".text\n.globl Entry\nEntry:\n" + body +
                          ("" if win_target else '.section .test,"a"\n.byte 42\n'), encoding="ascii")
        image = work / (target + (".exe" if win_target else ".elf"))
        flags = ("--LinkerScript", script) if target.startswith("BareMetal") else ()
        run(*compile_, source, image, "--TrustedAssembly", "--Target", target, "--EntryPoint", "Entry", *flags)
        run(*cli, "verify-artifact", image, "--Target", target, "--Kind", "Executable")
        headers = run("llvm-readobj", "--file-headers", "--sections", image).stdout
        if flags:
            assert "Entry: 0x20000" in headers and "Name: .test" in headers
        if win_target:
            assert "IMAGE_FILE_MACHINE_AMD64" in headers
        elif target == "LinuxX64" and sys.platform.startswith("linux"):
            run(image, status=42)

    alternative = "link" if windows else "ld"
    if shutil.which(alternative):
        host = Targets.identify("WindowsX64" if windows else "LinuxX64")
        flags = Targets.linker_driver(host, work, alternative)
        assert any("link" in flag.lower() if windows else flag.startswith("--ld-path=") for flag in flags)
        c = work / "Alternative.c"
        c.write_text("int main(void) { return 42; }\n", encoding="ascii")
        program = work / ("Alternative" + suffix)
        run("clang", c, *flags, "-o", program)
        run(program, status=42)
    try:
        Targets.linker_driver(Targets.identify("LinuxX64"), work, "clang")
    except FormatError as error:
        assert "Link001" in str(error)
    else:
        raise AssertionError("accepted a C compiler as a system linker")

    def c_object(name, code):
        c = work / (name + ".c")
        obj = work / (name + (".obj" if windows else ".o"))
        c.write_text(code, encoding="ascii")
        run("clang", "-c", c, "-o", obj)
        return obj

    def archive(name, obj):
        path = work / (name + (".lib" if windows else ".a"))
        run("llvm-ar", "rcsD", path, obj)
        return path

    bottom = archive("Bottom", c_object("Bottom", "int bottom(void) { return 42; }"))
    middle = archive("Middle", c_object("Middle", "int bottom(void); int middle(void) { return bottom(); }"))
    bridge = c_object("Bridge", "int middle(void); int bridge(void) { return middle(); }")
    app = work / "Application.rx"
    output = work / ("Application, Linked" + suffix)
    app.write_text('@ExternalName("bridge") Extern Function Bridge(): Int32;\n'
                   'Function Main(): Int32 => Unsafe(Bridge());\n', encoding="ascii")
    run(*compile_, app, output, "--LinkObject", middle, "--LinkObject", bridge, "--LinkObject", bottom, "--LinkMap")
    run(output, status=42)
    assert output.with_name(output.name + ".map").stat().st_size > 0

    library_source = work / "Provider.rx"
    library_source.write_text('@Export Function LibraryAnswer(): Int32 => 42;\n', encoding="ascii")
    app.write_text('@ExternalName("LibraryAnswer") Extern Function Answer(): Int32;\n'
                   'Function Main(): Int32 => Unsafe(Answer());\n', encoding="ascii")
    manifest = work / "Example.rxp"
    manifest.write_text('''Project Example {
    Artifact Provider { Entry = "Provider.rx"; Emit = "Shared"; }
    Artifact Application { Entry = "Application.rx"; Emit = "Executable"; LinkArtifact = "Provider"; }
}
''', encoding="ascii")
    run(*cli, "build", manifest)
    program = next((work / "Build").rglob("Application" + suffix))
    run(program, status=42)
    assert program.with_name("Provider.dll" if windows else "Provider.so").is_file()

    app.write_text("Function Entry(): Int32 => 42;\nSection Entry = \".chosen\";\n", encoding="ascii")
    startup = c_object("Startup", """
#if defined(_WIN32)
int Boot(void) { return 0; }
#else
void Boot(void) {}
#endif
""")
    boot = work / ("Boot.exe" if windows else "Boot.elf")
    run(*compile_, app, boot, "--Runtime", "Freestanding", "--EntryPoint", "Boot",
        "--StartupObject", startup, "--LinkMap")
    assert ".chosen" in run("llvm-readobj", "--sections", boot).stdout
    assert "Boot" in boot.with_name(boot.name + ".map").read_text(encoding="utf-8")
    previous = boot.read_bytes()
    failure = run(*compile_, app, boot, "--Runtime", "Freestanding", "--EntryPoint", "MissingStartup",
                  "--StartupObject", startup, status=1)
    assert boot.read_bytes() == previous and ("Native005" in failure.stderr or "Artifact001" in failure.stderr)

    sections = work / "Sections.ll"
    sections.write_text("""define void @_start() section ".boot" { ret void }
define i32 @Unreferenced() { ret i32 10 }
""", encoding="ascii")
    section_object = work / "Sections.o"
    run(build / ("EmitObject" + suffix), sections, section_object,
        "--Target", "LinuxX64", "--FunctionSections", "On")
    assert ".text.Unreferenced" in run("llvm-readobj", "--sections", section_object).stdout
    section_image = work / "Sections.elf"
    run(shutil.which("ld.lld"), "-m", "elf_x86_64", "-e", "_start", "--gc-sections", section_object, "-o", section_image)
    names = run("llvm-nm", section_image).stdout
    assert "_start" in names and "Unreferenced" not in names
    source.write_text(".text\n.globl ReadValue\nReadValue:\n  movl ExternalValue, %eax\n  ret\n"
                      ".data\n.globl ExternalValue\nExternalValue:\n  .long 42\n", encoding="ascii")
    rejected_image = work / "Relocation.so"
    failure = run(*compile_, source, rejected_image, "--TrustedAssembly", "--Target", "LinuxX64",
                  "--Emit", "shared", status=1)
    assert "Link003" in failure.stderr and not rejected_image.exists(), failure.stderr

    registration = archive("Register", c_object("Register", "#include <stdlib.h>\n"
        "#if defined(_WIN32)\n#pragma section(\".CRT$XCU\", read)\n"
        "static void initialize(void);\n"
        "__declspec(allocate(\".CRT$XCU\")) void (*registration)(void) = initialize;\n"
        "#else\n__attribute__((constructor))\n#endif\n"
        "static void initialize(void) { exit(42); }\n"))
    app.write_text("Function Main(): Int32 => 1;\n", encoding="ascii")
    for command in (compile_, [native]):
        run(*command, app, output)
        run(output, status=1)
        run(*command, app, output, "--WholeArchive", registration)
        run(output, status=42)

    app.write_text('@ExternalName("Unresolved") Extern Function Missing(): Int32;\n'
                   'Function Main(): Int32 => Unsafe(Missing());\n', encoding="ascii")
    previous = output.read_bytes()
    assert "Native005" in run(*compile_, app, output, status=1).stderr
    failure = run(native, app, output, "--Json", status=1)
    records = [json.loads(line) for line in failure.stderr.splitlines()]
    assert any("Native005" in str(record) and "Unresolved" in str(record) for record in records)
    assert output.read_bytes() == previous


if __name__ == "__main__":
    verify(*(Path(arg).resolve() for arg in sys.argv[1:]))
    print("Native linker selection, dependency order, output validation, and failure diagnostics passed.")
