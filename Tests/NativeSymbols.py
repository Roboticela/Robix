"""Verify names at the source, LLVM, object, and linker boundaries."""
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter, seed = (build / (name + suffix) for name in ("Robixc", "Robix", "Seed"))
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (result.args, result.stdout, result.stderr)
        return result

    packages = work / "Packages/Demo"
    packages.mkdir(parents=True)
    (packages / "Names.rx").write_text("""Package Demo.Names Version "1.0.0" Edition "1";
Namespace Tools { Function Answer(): Int32 => 40; }
""", encoding="ascii")
    source = work / "Names.rx"
    source.write_text("""Import Demo.Names;
Extern Function Provider(value: Int32): Int32;
Function ForeignCall(value: Int32): Int32 => Unsafe(Provider(value));
Function Choose(value: Int32): Int32 => value;
Overload Function Choose(value: UInt8): UInt8 => value;
Overload Function Choose(value: Bool): Int32 { If (value) { Return 2; } Return 0; }
Struct Box<T> { Var value: T; }
Class Owner {
    Var number: Int32;
    Constructor(value: Int32) { Return Fields(value); }
    Destructor() { Return; }
    Function Read(): Int32 { Return number; }
    Static Function Start(): Int32 { Return Demo.Names.Tools.Answer(); }
}
Function Main(): Int32 {
    Var owner = Owner(Owner.Start());
    Var box = Box<Int32>(owner.Read());
    Return Choose(box.value) + Choose(True);
}
""", encoding="ascii")
    ir = work / "Names.ll"
    run(compiler, source, ir, "--Emit", "IR")
    text = ir.read_text(encoding="ascii").replace('"', "")
    for symbol in ("@rx_Provider(", "@Robix.ForeignCall(", "@Demo.Names.Tools.Answer(",
                   "@Owner.Read(", "@Owner.Start(", "@Owner.$constructor.0(", "@Owner.$destructor(",
                   "@Owner.$unwind(", "@Robix.Choose.$overload$1$4$Bool(",
                   "@Robix.Choose.$overload$1$5$UInt8(", "%class.Box$1$5$Int32", "@main("):
        assert symbol in text, symbol
    run(interpreter, source, "--Verify")
    alternate = work / "Reordered.rx"
    original = source.read_text(encoding="ascii")
    declarations = re.findall(r"^Overload Function Choose.*$", original, re.MULTILINE)
    alternate.write_text(original.replace("\n".join(declarations), "\n".join(reversed(declarations))),
                         encoding="ascii")
    reordered = work / "Reordered.ll"
    run(compiler, alternate, reordered, "--Emit", "IR")
    pattern = r"Robix\.Choose\.\$overload[\w$]*"
    assert set(re.findall(pattern, text)) == set(re.findall(pattern, reordered.read_text(encoding="ascii")))

    library_source = work / "Library.rx"
    library_source.write_text("""@Internal Function Helper(value: Int32): Int32 => value + 2;
@Export Function AddTwo(value: Int32): Int32 => Helper(value);
@ExternalName("native_enabled")
Function Enabled(value: Bool): Bool => value;
""", encoding="ascii")
    output_ir = work / "Library.ll"
    run(seed, "--Library", library_source, output_ir)
    lowered = output_ir.read_text(encoding="ascii")
    assert "define internal i32 @Robix.Helper(" in lowered
    assert re.search(r"define (dllexport )?i32 @AddTwo\(", lowered)
    assert re.search(r"define (dllexport )?(zeroext )?i1 @native_enabled\(", lowered)
    shared = work / ("Symbols.dll" if os.name == "nt" else "Symbols.so")
    for command, kind in (([compiler], "Shared"), ([*cli, "compile"], "shared")):
        run(*command, library_source, shared, "--Emit", kind)
        run(sys.executable, "-c", """import ctypes, sys
library = ctypes.CDLL(sys.argv[1])
assert library.AddTwo(40) == 42
library.native_enabled.argtypes = [ctypes.c_bool]
library.native_enabled.restype = ctypes.c_bool
assert library.native_enabled(True) and not library.native_enabled(False)
assert not hasattr(library, "Robix.Helper")
""", shared)

    consumer = work / "Consumer.c"
    consumer.write_text("""int AddTwo(int value);
int main(void) { return AddTwo(40); }
""", encoding="ascii")
    obj = work / ("Symbols.obj" if os.name == "nt" else "Symbols.o")
    run(compiler, library_source, obj, "--Emit", "Object")
    linked = work / ("Consumer" + suffix)
    run("clang", consumer, obj, build / "Host.o", "-o", linked)
    run(linked, status=42)

    elf_source = work / "ElfSymbols.rx"
    elf_source.write_text("""@Weak Function Overrideable(): Int32 => 2;
@Hidden Function LocalExport(): Int32 => Overrideable();
""", encoding="ascii")
    arm_ir = work / "ElfSymbols.ll"
    run(seed, "--Library", "--Freestanding", "--AbiTarget", "LinuxARM64", elf_source, arm_ir)
    lowered = arm_ir.read_text(encoding="ascii")
    assert "define weak i32 @Robix.Overrideable(" in lowered
    assert "define hidden i32 @Robix.LocalExport(" in lowered
    native_object = work / "Weak.o"
    run(build / ("EmitObject" + suffix), arm_ir, native_object, "--Target", "LinuxARM64")
    symbols = run("llvm-readobj", "--symbols", native_object).stdout
    assert "Binding: Weak" in symbols and "STV_HIDDEN" in symbols
    if os.name == "nt":
        assert "Native004" in run(compiler, elf_source, "--Verify", status=1).stderr

    outputs = run(compiler, "--Demangle", "Robix.Choose.$overload$1$5$UInt8",
                  "Box$1$5$Int32.Check", "Owner.$destructor.body", "native_enabled").stdout.splitlines()
    assert outputs == ["Choose(UInt8)", "Box<Int32>.Check", "Owner.Destructor", "native_enabled"]

    source.write_text("""Struct Box<T> {
    Var value: T;
    Function Check(): Int32 { Panic; }
}
Function Main(): Int32 { Var box = Box<Int32>(1); Return box.Check(); }
""", encoding="ascii")
    run(compiler, source, linked, "--DebugInfo")
    failure = subprocess.run([linked], capture_output=True, text=True, timeout=30)
    assert failure.returncode and "Box<Int32>.Check" in failure.stderr, failure.stderr
    assert "Box<Int32>.Check" in run("llvm-dwarfdump", "--debug-info", linked).stdout

    duplicate = '''Function Choose(): Int32 => 42;
@ExternalName("Robix.Choose") Function Other(): Int32 => 1;
Function Main(): Int32 => Choose();
'''
    for program in (duplicate, '''@Export Function Example(): Int32 => 42;
@ExternalName("Example") Extern Function Provider(): Int32;
Function Main(): Int32 => Example();
'''):
        source.write_text(program, encoding="ascii")
        for tool in (compiler, interpreter):
            assert "Native002" in run(tool, source, "--Verify", status=1).stderr

    source.write_text("""@ExternalName("MissingProvider") Extern Function Provider(): Int32;
Function Main(): Int32 => Unsafe(Provider());
""", encoding="ascii")
    for command in ([compiler], [*cli, "compile"]):
        diagnostic = run(*command, source, linked, status=1).stderr
        assert "Native005" in diagnostic and "MissingProvider" in diagnostic


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Native symbol identities and linkage verified.")
