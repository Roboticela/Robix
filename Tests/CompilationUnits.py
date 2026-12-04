"""Run the Edition 1 compilation-unit contracts through both frontend tools."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"
    output = work / ("Program" + suffix)

    def run(tool, *args, status=0, diagnostic=None):
        result = subprocess.run([tool, *args], capture_output=True, text=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        if diagnostic is not None:
            assert diagnostic in result.stderr, result.stderr

    source.write_text("// An empty library unit is valid.\n", encoding="ascii")
    for tool in (compiler, interpreter):
        run(tool, source, "--Verify")
    run(interpreter, source, status=1, diagnostic="[Unit002]")

    source.write_text("""Import Syntax Robix.Language.{When};
Function Sink(value: Int32): Void { Return; }
Sink(0);
Mut Var answer: Int32 = 0;
When (True) { answer = 42; }
Return answer;
""", encoding="ascii")
    for tool in (compiler, interpreter):
        run(tool, source, "--Verify", status=1, diagnostic="[Unit001]")
    run(interpreter, source, "--Script", status=42)
    run(compiler, source, output, "--Script")
    run(output, status=42)

    source.write_text("Function Main(): Int32 { Return Later(); } "
                      "Function Later(): Int32 { Return 42; }", encoding="ascii")
    run(compiler, source, "--Verify", status=1, diagnostic="Later")
    source.write_text("Function Main(): Int32 { Return 0; } Return 0;", encoding="ascii")
    run(compiler, source, "--Script", "--Verify", status=1, diagnostic="conflict with Main")

    manifest_header = 'Package Acme.Values Version "1.0.0" Edition "1";\n'
    packages = work / "Packages"
    vendor = packages / "Acme"
    vendor.mkdir(parents=True)
    entry, part = vendor / "Values.rx", vendor / "First.rx"
    part.write_text(manifest_header + "Const BASE = 40; Struct Left { Var count: Int32; }", encoding="ascii")
    package = """Source "First.rx";
Const ANSWER = BASE + 2;
Struct Right { Var count: Int32; }
Function Read(): Int32 { Return ANSWER; }
"""
    entry.write_text(manifest_header + package, encoding="ascii")
    source.write_text("Import Acme.Values.{Left, Right, Read}; "
                      "Function Main(): Int32 { Var left = Left(20); Var right = Right(22); "
                      "Return Read(); }", encoding="ascii")
    run(interpreter, source, "--PackageRoot", packages, status=42)
    entry.write_text(manifest_header + package + "Const BASE = 0;", encoding="ascii")
    run(compiler, source, "--Verify", "--PackageRoot", packages, status=1, diagnostic="duplicate or reserved constant")
    entry.write_text(manifest_header + "Var global = 42;", encoding="ascii")
    run(compiler, source, "--Verify", "--PackageRoot", packages, status=1, diagnostic="[Unit001]")

    test = work / "Program.test.rx"
    test.write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    run(compiler, test, "--Verify")
    run(compiler, test, output, status=1, diagnostic="[Unit003]")
    assert not (work / "Unexpected.o").exists()
    run(compiler, test, work / "Unexpected.o", "--Emit", "Object", status=1, diagnostic="[Unit003]")
    assert not (work / "Unexpected.o").exists()
    for tool in (compiler, interpreter):
        for extension, diagnostic in ((".rxu", "[Unit004]"), (".rx3d", "[Unit004]"), (".txt", "[Unit005]")):
            run(tool, source.with_suffix(extension), "--Verify", status=1, diagnostic=diagnostic)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.12 compilation units and source roles passed")
