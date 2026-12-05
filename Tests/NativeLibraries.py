"""Check hosted library generation and package-native loader contracts."""
import os
from pathlib import Path
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    windows = os.name == "nt"
    suffix = ".exe" if windows else ""
    compiler = build / ("Robixc" + suffix)
    interpreter = build / ("Robix" + suffix)
    emitter = build / ("EmitObject" + suffix)
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]
    target = "WindowsX64" if windows else "LinuxX64"
    source = work / "Symbols.rx"
    source.write_text("""Package Demo.Native Version "1.0.0" Edition "1";
Private Function Hidden(): Int32 => 19;
Function Answer(): Int32 => Hidden() + 23;
""", encoding="ascii")
    c_api = work / "Public.rx"
    c_api.write_text("""@Export Function Answer(): Int32 => 42;""", encoding="ascii")

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (result.args, result.stdout, result.stderr)
        return result

    def check_artifact(path, role, status=0):
        return run(*cli, "verify-artifact", path, "--Kind", role, "--Target", target, status=status)

    for label, command, kinds in (("Native", [compiler], ("Static", "Shared")),
                                  ("Managed", [*cli, "compile"], ("static", "shared"))):
        area = work / label
        area.mkdir()
        archive = area / ("Provider.lib" if windows else "libProvider.a")
        run(*command, source, archive, "--Emit", kinds[0])
        contents = archive.read_bytes()
        run(*command, source, archive, "--Emit", kinds[0])
        assert contents == archive.read_bytes()
        check_artifact(archive, "Static")
        assert "Demo.Native.Answer.$pkg$11$1" in run("llvm-nm", "--extern-only", archive).stdout
        assert "Demo.Native.Hidden" not in run("llvm-nm", "--extern-only", archive).stdout

        shared = area / ("Provider.dll" if windows else "libProvider.so")
        run(*command, source, shared, "--Emit", kinds[1])
        check_artifact(shared, "Shared")
        if windows:
            imports = shared.with_name("Provider.Import.lib")
            check_artifact(imports, "Import")
            assert "Artifact001" in check_artifact(imports, "Static", 1).stderr
            assert "Artifact001" in check_artifact(archive, "Import", 1).stderr
            exports = run("llvm-readobj", "--coff-exports", shared).stdout
        else:
            assert "Library soname: [libProvider.so]" in run("llvm-readobj", "--dynamic-table", shared).stdout
            exports = run("llvm-nm", "--dynamic", "--defined-only", shared).stdout
        assert "Demo.Native.Answer.$pkg$11$1" in exports and "Demo.Native.Hidden" not in exports

        exported_c = area / ("Public.dll" if windows else "libPublic.so")
        run(*command, c_api, exported_c, "--Emit", kinds[1])
        run(sys.executable, "-c", "import ctypes,sys; assert ctypes.CDLL(sys.argv[1]).Answer() == 42", exported_c)

    def c_archive(directory, name, code):
        directory.mkdir(parents=True, exist_ok=True)
        text = directory / (name + ".c")
        object_file = directory / (name + ".o")
        archive = directory / (name + (".lib" if windows else ".a"))
        text.write_text(code, encoding="ascii")
        run("clang", *(["-fPIC"] if not windows else []), "-c", text, "-o", object_file)
        run("llvm-ar", "rcsD", archive, object_file)
        return archive

    search = work / "Search"
    wrong = c_archive(search, "Find", "int find_answer(void) { return 1; }\n")
    c_archive(search / target, "Find", "int find_answer(void) { return 42; }\n")
    source.write_text(f'''@NativeLibrary("{wrong.name}") @ExternalName("find_answer")
Extern Function FindAnswer(): Int32;
Function Main(): Int32 => Unsafe(FindAnswer());
''', encoding="ascii")
    executable = work / ("Run" + suffix)
    for command in ([compiler], [*cli, "compile"]):
        run(*command, source, executable, "--LibraryDirectory", search)
        run(executable, status=42)

    packaged = work / "Libraries"
    packaged.mkdir()
    library = work / "Managed" / ("Public.dll" if windows else "libPublic.so")
    file = packaged / f"Demo.Public.{target}{library.suffix}"
    shutil.copy2(library, file)
    paired = ""
    if windows:
        import_file = packaged / f"Demo.Public.{target}.Import.lib"
        shutil.copy2(library.with_name("Public.Import.lib"), import_file)
        paired = f'NativeArtifact Link {{ File = "{import_file.name}"; Role = "Import"; TargetName = "{target}"; }}'

    (packaged / "Program.rx").write_text('''@ExternalName("Answer") Extern Function Answer(): Int32;
Function Main(): Int32 => Unsafe(Answer());
''', encoding="ascii")
    manifest = packaged / "Public.rxp"
    record = f'''Package Public {{ Entry = "Program.rx";
NativeArtifact Runtime {{ File = "{file.name}"; Role = "Shared"; TargetName = "{target}";
    LoaderName = "{library.name}"; RuntimeAbi = "1"; }}
{paired}
}}'''
    output = packaged / ("App" + suffix)
    manifest.write_text(record, encoding="ascii")
    run(*cli, "compile", manifest, output)
    assert (packaged / library.name).read_bytes() == library.read_bytes()
    run(output, status=42)
    if not windows:
        dynamic = run("llvm-readobj", "--dynamic-table", output).stdout
        assert "$ORIGIN" in dynamic and library.name in dynamic
    manifest.write_text(record.replace('RuntimeAbi = "1"', 'RuntimeAbi = "99"'), encoding="ascii")
    result = run(*cli, "compile", manifest, output, status=1)
    assert "Native006" in result.stderr and "runtime ABI" in result.stderr
    unexpected = "Unexpected.dll" if windows else "libUnexpected.so"
    manifest.write_text(record.replace(f'LoaderName = "{library.name}"', f'LoaderName = "{unexpected}"'), encoding="ascii")
    assert "Native006" in run(*cli, "compile", manifest, output, status=1).stderr
    if windows:
        shutil.copy2(work / "Managed" / "Provider.lib", import_file)
        manifest.write_text(record, encoding="ascii")
        assert "Artifact001" in run(*cli, "compile", manifest, output, status=1).stderr

    hooks = c_archive(work, "Hooks", """#include <stdlib.h>
static int value;
static int *observer;
void begin_library(void) { value = 42; }
void end_library(void) { if (observer) *observer = 73; }
void watch_library(int *address) { observer = address; }
int read_library(void) { return value; }
void *get_memory(size_t size) { return malloc(size); }
void drop_memory(void *storage) { free(storage); }
void consume_memory(int *storage) { if (*storage != 42) abort(); free(storage); }
""")
    hook_program = f'''@NativeLibrary("{hooks.name}") @ExternalName("begin_library") Extern Function Start(): Void;
@ExternalName("end_library") Extern Function Stop(): Void;
@ExternalName("read_library") Extern Function Read(): Int32;
@ExternalName("watch_library") Extern Function Watch(address: Ptr): Void;
@LibraryInit Function Begin(): Void {{ Unsafe(Start()); Return; }}
@LibraryShutdown Function Shutdown(): Void {{ Unsafe(Stop()); Return; }}
@Export Function Answer(): Int32 => Unsafe(Read());
@Export Function Observe(address: Ptr): Void {{ Unsafe(Watch(address)); Return; }}
'''
    source.write_text(hook_program, encoding="ascii")
    shared = work / ("HooksProgram.dll" if windows else "libHooksProgram.so")
    run(compiler, source, shared, "--Emit", "Shared")
    run(sys.executable, "-c", """import _ctypes, ctypes, os, sys
library = ctypes.CDLL(sys.argv[1])
assert library.Answer() == 42
observer = ctypes.c_int()
library.Observe.argtypes = [ctypes.c_void_p]
library.Observe(ctypes.byref(observer))
close = _ctypes.FreeLibrary if os.name == 'nt' else _ctypes.dlclose
close(library._handle)
assert observer.value == 73
""", shared)
    source.write_text(hook_program.replace("Function Shutdown(): Void", "Function Shutdown(value: Int32): Void"),
                      encoding="ascii")
    for tool in (compiler, interpreter):
        assert "Native006" in run(tool, source, "--Verify", status=1).stderr

    ownership = f'''@NativeLibrary("{hooks.name}") @ExternalName("get_memory")
Extern Function GetMemory(bytes: USize): Ptr?;
@ExternalName("drop_memory") Extern Function DropMemory(address: Ptr): Void;
@ExternalName("consume_memory") Unsafe Extern Function Consume(address: Ptr): Void;
Allocator Vendor = GetMemory, DropMemory;
ForeignContract Consume = TakesOwnership, Vendor;
Function Main(): Int32 {{ Var owner = OwnWith(Vendor, 42); TransferToNative(Consume, Move(owner)); Return 42; }}
'''
    source.write_text(ownership, encoding="ascii")
    run(compiler, source, executable)
    run(executable, status=42)
    source.write_text(ownership.replace("OwnWith(Vendor, 42)", "Own(42)"), encoding="ascii")
    for tool in (compiler, interpreter):
        assert "Ownership003" in run(tool, source, "--Verify", status=1).stderr

    source.write_text("""Enum Failure { Broken }
@Export Function ExportFailure(): Int32 Throws Failure { Throw Failure.Broken; }
""", encoding="ascii")
    for tool in (compiler, interpreter):
        assert "Native004" in run(tool, source, "--Verify", status=1).stderr

    asm = work / "LoadIdentity.s"
    asm.write_text(".text\n.globl entry\nentry:\n  ret\n", encoding="ascii")
    versioned = work / "libNative.so.3"
    run(*cli, "compile", asm, versioned, "--Emit", "shared", "--Target", "LinuxX64", "--TrustedAssembly")
    assert "Library soname: [libNative.so.3]" in run("llvm-readobj", "--dynamic-table", versioned).stdout
    ir = work / "Sections.ll"
    ir.write_text("""@ExternalValue = external global i32
define i32 @LibraryAnswer() {
    %value = load i32, ptr @ExternalValue
    ret i32 %value
}
""", encoding="ascii")
    elf_object = work / "Pic.o"
    run(emitter, ir, elf_object, "--Target", "LinuxX64", "--Relocation", "PIC", "--FunctionSections", "On")
    assert ".text.LibraryAnswer" in run("llvm-readobj", "--sections", elf_object).stdout
    assert "GOTPCREL" in run("llvm-readobj", "--relocations", elf_object).stdout
    shared_pic = work / "Pic.so.1"
    linker = "ld.lld.exe" if windows else "ld.lld"
    run(linker, "-m", "elf_x86_64", "-shared", "-soname", shared_pic.name, elf_object, "-o", shared_pic)
    assert "TEXTREL" not in run("llvm-readobj", "--dynamic-table", shared_pic).stdout

    source.write_text("""@Internal Function Discarded(): Int32 => 19;
@Export Function Retained(): Int32 => 42;
""", encoding="ascii")
    run(compiler, source, shared, "--Emit", "Shared", "--Profile", "Release")
    run(sys.executable, "-c", """import ctypes, sys
library = ctypes.CDLL(sys.argv[1])
assert library.Retained() == 42 and not hasattr(library, "Robix.Discarded")
assert library.rx_RobixRuntimeAbiV1() == 1
""", shared)


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Static, shared, import, and public library API checks passed.")
