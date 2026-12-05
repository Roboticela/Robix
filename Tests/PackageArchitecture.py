"""Exercise the managed package lifecycle and constrained compiler extensions."""
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BOOT = ROOT / "Bootstrap/Build.py"


def command(*args, status=0):
    result = subprocess.run(args, capture_output=True, text=True, timeout=35)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def verify(compiler, interpreter, work):
    workspace = work / "Author"
    workspace.mkdir(parents=True)
    repo = work / "Repository"
    build = (sys.executable, "-B", BOOT, "--BuildDir", compiler.parent)
    author = workspace / "Tools.rx"
    author.write_text("""Package Acme.Tools Version "1.2.3" Edition "1";
Namespace Numbers {
    Module Basic {
        Const BASE = 40;
        Struct Box<T> {
            Var stored: T;
            Function Read(): T { Return stored; }
        }
        Function Calculate(): Int32 {
            Var result = Box<Int32>(BASE);
            Return result.Read() + 1;
        }
        Function UnusedLibraryEntry(): Int32 { Return 999; }
    }
    Module Other {
        Function Calculate(): Int32 { Return 1; }
    }
}
""", encoding="ascii")
    manifest = workspace / "Tools.rxp"
    manifest.write_text('Package Tools { Entry = "Tools.rx"; Version = "1.2.3"; }', encoding="ascii")
    result = command(*build, "publish", manifest, "--Repository", repo)
    published = json.loads(result.stdout)
    assert published["Name"] == "Acme.Tools" and published["Version"] == "1.2.3"
    installed = repo / "Acme/Tools.rx"
    assert installed.read_bytes() == author.read_bytes()
    assert "already published" in command(*build, "publish", manifest, "--Repository", repo, status=1).stderr

    source = work / "Application.rx"
    executable = work / ("Application" + compiler.suffix)
    app = """Import Acme.Tools Version "^1.2.0";
Function Main(): Int32 {
    Return Acme.Tools.Numbers.Basic.Calculate() + Acme.Tools.Numbers.Other.Calculate();
}
"""
    source.write_text(app, encoding="ascii")
    command(interpreter, source, "--PackageRoot", repo, status=42)
    command(compiler, source, executable, "--PackageRoot", repo)
    command(executable, status=42)
    obj = work / "Application.o"
    command(compiler, source, obj, "--PackageRoot", repo, "--Emit", "Object")
    symbols = command("llvm-nm", "--defined-only", obj).stdout
    assert "Acme.Tools.Numbers.Basic.Calculate" in symbols and "UnusedLibraryEntry" not in symbols, symbols
    library = work / "Tools.o"
    command(compiler, author, library, "--Emit", "Object")
    assert "Acme.Tools.Numbers.Basic.UnusedLibraryEntry" in command("llvm-nm", "--defined-only", library).stdout
    source.write_text(app.replace("^1.2.0", "^2.0.0"))
    assert "[Package004]" in command(compiler, source, "--PackageRoot", repo, "--Verify", status=1).stderr
    source.write_text(app.replace("Acme.Tools Version", "Acme.tools Version"))
    wrong_case = command(compiler, source, "--PackageRoot", repo, "--Verify", status=1)
    assert "[03.18]" in wrong_case.stderr and "[Package005]" in wrong_case.stderr
    source.write_text(app.replace('Version "^1.2.0";', 'Version "1.2.3";\nImport Acme.Tools Version "1.2.4";'))
    assert "[Package004]" in command(compiler, source, "--PackageRoot", repo, "--Verify", status=1).stderr

    policy = repo / "Acme/Policy.rx"
    policy.write_text("""Package Acme.Policy Version "1.0.0" Edition "1";
Extension Contract(NoAllocation, NoOwnership);
Extension Privileged;
Validator Small = StackLimit(1024);
Attribute Compact = Small;
Validator IsBoolean = ReturnsBool;
Attribute BooleanResult = IsBoolean;
""", encoding="ascii")
    source.write_text("""Import Acme.Policy;
[Compact] Function Measure(): Int32 { Return 42; }
Function Main(): Int32 { Return Measure(); }
""")
    assert "[Package007]" in command(interpreter, source, "--PackageRoot", repo, status=1).stderr
    trust = ("--TrustPackage", "Acme.Policy")
    command(interpreter, source, "--PackageRoot", repo, *trust, status=42)
    for attribute in ("@Compact", "@Acme.Policy.Compact"):
        source.write_text(source.read_text().replace("[Compact]", attribute))
        command(compiler, source, "--PackageRoot", repo, *trust, "--Verify")
        command(interpreter, source, "--PackageRoot", repo, *trust, status=42)
        source.write_text(source.read_text().replace(attribute, "[Compact]"))
    for attributes in ("@Compact @BooleanResult", "[Compact] @BooleanResult", "@BooleanResult [Compact]"):
        source.write_text(f"Import Acme.Policy; {attributes} Function Ready(): Bool => True; "
                          "Function Main(): Int32 { If (Ready()) { Return 42; } Return 0; }")
        command(interpreter, source, "--PackageRoot", repo, *trust, status=42)
        source.write_text(source.read_text().replace("Ready(): Bool => True", "Ready(): Int32 => 1"))
        assert "[Package009]" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr
    source.write_text("Import Acme.Policy; [Compact] Function Measure(): Int32 { Return 42; } "
                      "Function Main(): Int32 { Return Measure(); }")
    text = source.read_text()
    source.write_text(text.replace("[Compact]", "[Compact] @Acme.Policy.Compact"))
    assert "[Attribute005]" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr
    source.write_text(text)
    source.write_text(source.read_text().replace("[Compact]", "@Compact"))
    policy.write_text(policy.read_text().replace("StackLimit(1024)", "StackLimit(1)"))
    assert "local stack budget exceeded" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr
    policy.write_text(policy.read_text().replace("StackLimit(1)", "StackLimit(1024)") +
                      "[SuppressSafety] Function Forged(): Int32 { Return 0; }\n")
    assert "[Safety001]" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr
    source.write_text("Function Other(): Int32 => 42; @Missing Function Main(): Int32 => Other();")
    assert "[Attribute001]" in command(compiler, source, "--Verify", status=1).stderr
    for arguments in ("4096", "Bytes: 4096"):
        source.write_text(f"@MemoryBudget({arguments}) Function Main(): Int32 => 42;")
        command(interpreter, source, status=42)
    source.write_text("@MemoryBudget(1) Function Main(): Int32 => 42;")
    for tool in (compiler, interpreter):
        assert "local stack budget exceeded" in command(tool, source, "--Verify", status=1).stderr
    for arguments in ("()", "(1, 2)", "(4096,)", "(Size: 4096)",
                      "(Bytes: 4096, Bytes: 2048)", "(Bytes: 4096, 2048)"):
        source.write_text(f"@MemoryBudget{arguments} Function Main(): Int32 => 42;")
        assert "[Attribute003]" in command(compiler, source, "--Verify", status=1).stderr
    source.write_text("Const Function Limit(): UInt64 { Return 2048 + 2048; } "
                      "@MemoryBudget(Bytes: Limit()) Function Main(): Int32 => 42;")
    command(interpreter, source, status=42)
    for argument in ("Runtime()", "0", "True"):
        source.write_text(f"Function Runtime(): UInt64 => 4096; "
                          f"@MemoryBudget({argument}) Function Main(): Int32 => 42;")
        for tool in (compiler, interpreter):
            assert "[Attribute004]" in command(tool, source, "--Verify", status=1).stderr
    source.write_text("@MemoryBudget(4096) Struct Data { Var number: Int32; } "
                      "@MemoryBudget(4096) Async Function Read(): Int32 => Data(42).number; "
                      "Function Main(): Int32 => Await(Read());")
    command(interpreter, source, status=42)
    source.write_text("@MemoryBudget(1) Struct Data { Var number: Int32; } Function Main(): Int32 => 42;")
    assert "object storage budget exceeded" in command(compiler, source, "--Verify", status=1).stderr
    for target in ("Const Answer = 42;", "Extern Function Answer(): Int32;",
                   "Struct Data<T> { Var number: T; }"):
        source.write_text(f"@MemoryBudget(4096) {target} Function Main(): Int32 => 42;")
        assert "[Attribute002]" in command(compiler, source, "--Verify", status=1).stderr
    baseline = "@MemoryBudget(4096) Function Main(): Int32 => 42;"
    for duplicate in ("@MemoryBudget(2048) " + baseline, baseline + " MemoryBudget Main = 2048;",
                      "MemoryBudget Main = 2048; " + baseline):
        source.write_text(duplicate)
        assert "[Attribute005]" in command(compiler, source, "--Verify", status=1).stderr
    schema = ('Attribute Class Label(Function, Struct) { Var Text: String; Var Level: Int32; } '
              'Attribute Class Audit(Class) {} ')
    source.write_text(schema + '@Label(Level: 2 + 1, Text: "value") Struct Data { Var number: Int32; } '
                      '@Audit Class RecordEntry {} @Label("entry", 1) Function Main(): Int32 => Data(42).number;')
    command(interpreter, source, status=42)
    annotated = work / "Annotated.ll"
    command(compiler, source, annotated, "--Emit", "IR")
    ir = annotated.read_text(encoding="ascii")
    assert '!robix.attributes = !{!0, !1, !2}' in ir
    assert '!{!"Struct", !"Data", !"Label", !"Text", !"String", !"value", !"Level", !"Int32", !"3"}' in ir
    assert '!{!"Class", !"RecordEntry", !"Audit"}' in ir
    for applied, diagnostic in (('@Label("missing")', "Attribute003"), ('@Label("data", True)', "Attribute004"),
                                ('@Label(Level: 1, "data")', "Attribute003"), ('@Audit', "Attribute002")):
        source.write_text(schema + f"{applied} Function Main(): Int32 => 42;")
        assert f"[{diagnostic}]" in command(compiler, source, "--Verify", status=1).stderr
    annotation = repo / "Acme/Annotation.rx"
    annotation.write_text('Package Acme.Annotation Version "1.0.0" Edition "1";\n' + schema +
                          'Extension Contract(NoAllocation, NoOwnership); Validator Boolean = ReturnsBool; '
                          'Attribute Class CheckResult(Function) Validates Boolean { Var Tag: String; } '
                          'Attribute Class InlineCall(Function) Transforms Inline {} '
                          'Attribute Class SeparateCall(Function) Transforms NoInline {}')
    source.write_text('Import Acme.Annotation.{Label}; @Label("imported", 1) Function Main(): Int32 => 42;')
    command(interpreter, source, "--PackageRoot", repo, status=42)
    source.write_text('Import Acme.Annotation.{CheckResult}; @CheckResult("ready") Function Ready(): Bool => True; '
                      'Function Main(): Int32 { If (Ready()) { Return 42; } Return 0; }')
    command(interpreter, source, "--PackageRoot", repo, status=42)
    source.write_text(source.read_text().replace("Ready(): Bool => True", "Ready(): Int32 => 1"))
    for tool in (compiler, interpreter):
        assert "[Package009]" in command(tool, source, "--PackageRoot", repo, "--Verify", status=1).stderr
    source.write_text('Import Acme.Annotation.{InlineCall, SeparateCall}; @InlineCall Function Read(): Int32 => 42; '
                      '@SeparateCall Function Main(): Int32 => Read();')
    command(interpreter, source, "--PackageRoot", repo, status=42)
    command(compiler, source, annotated, "--PackageRoot", repo, "--Emit", "IR")
    lowered = annotated.read_text(encoding="ascii")
    for symbol, attribute in (("Robix.Read", "alwaysinline"), ("main", "noinline")):
        definition = re.search(rf"(?m)^define [^\n]*@{re.escape(symbol)}\(\)[^\n]*$", lowered)
        assert definition, lowered
        group = re.search(r"#(\d+)", definition[0])
        attributes = re.search(rf"(?m)^attributes #{group[1]} = \{{([^\n]*)\}}$", lowered)[1] if group else definition[0]
        assert re.search(rf"\b{attribute}\b", attributes), attributes
    source.write_text(source.read_text().replace("@InlineCall Function", "@InlineCall @SeparateCall Function"))
    assert "[Attribute005]" in command(compiler, source, "--PackageRoot", repo, "--Verify", status=1).stderr
    intrinsic = repo / "Acme/Arithmetic.rx"
    intrinsic_source = ('Package Acme.Arithmetic Version "1.0.0" Edition "1";\n'
                        'Extension Contract(NoAllocation, NoOwnership); Extension Privileged; '
                        'Attribute Class Minimum(Function) Intrinsic UnsignedMinimum {} '
                        '@Minimum Function Smaller(first: UInt32, second: UInt32): UInt32;')
    intrinsic.write_text(intrinsic_source)
    source.write_text('Import Acme.Arithmetic.{Smaller}; Function Main(): Int32 => Smaller(70, 42) As Int32;')
    assert "[Package007]" in command(compiler, source, "--PackageRoot", repo, "--Verify", status=1).stderr
    native_trust = ("--TrustPackage", "Acme.Arithmetic")
    command(interpreter, source, "--PackageRoot", repo, *native_trust, status=42)
    command(compiler, source, annotated, "--PackageRoot", repo, *native_trust, "--Emit", "IR")
    assert "call i32 @llvm.umin.i32" in annotated.read_text(encoding="ascii")
    intrinsic.write_text(intrinsic_source.replace("first: UInt32", "first: Int32"))
    assert "[Attribute007]" in command(compiler, source, "--PackageRoot", repo, *native_trust, "--Verify", status=1).stderr

    source.write_text("Import Acme.Policy; Function Main(): Int32 { Return 0; }\n")
    header = 'Package Acme.Policy Version "1.0.0" Edition "1";\n'
    contract = "Extension Contract(NoAllocation, NoOwnership);\n"
    for payload, code in [
        ("Syntax Unless = If;", "Package006"),
        (contract + "Infix Function Bad(value: Ptr, count: Int32): Ptr { Return value; }", "Package008"),
        (contract + "Infix Function Bad(value: Int32, count: Int32): Int32 { "
                    "Var cell = Own(value); Return ReadCell(cell); }", "NoAllocation contract violated"),
        (contract + "Validator Forbidden = ReadEnvironment;", "unsupported declarative validator"),
        ("Extern Function Privilege(): Int32;", "managed packages cannot declare native Extern"),
        ("Function Read(pointer: Ptr): Int32 { Return Unsafe(Load(pointer)); }", "managed packages cannot use raw Unsafe"),
    ]:
        policy.write_text(header + payload)
        result = command(compiler, source, "--PackageRoot", repo, "--Verify", status=1)
        assert code in result.stderr, result.stderr

    declaration = "Function Calculate(): Int32 { Return Acme.Tools.Numbers.Basic.Calculate(); }"
    policy.write_text(header + declaration)
    source.write_text("Import Acme.Tools; Import Acme.Policy; Function Main(): Int32 { Return Acme.Policy.Calculate(); }")
    denied = command(compiler, source, "--PackageRoot", repo, "--Verify", status=1)
    assert "must import its qualified dependencies" in denied.stderr
    policy.write_text(header + "Import Acme.Tools;\n" + declaration)
    command(interpreter, source, "--PackageRoot", repo, status=41)

    catalog = json.loads(command(*build, "packages").stdout)
    available = {entry["Name"] for entry in catalog if entry["Status"] == "Available"}
    assert available == {"Robix.Core", "Robix.Interop", "Robix.Language", "Robix.Memory"}
    for package in sorted(available):
        checked = command(*build, "package-check", ROOT / f"Packages/Builtin/{package}/{package}.rxp", "--Rounds", "1")
        assert "Memory growth" in checked.stderr and "median" in checked.stdout

    source.write_text("Import Robix.Language; [Predicate] Function Wrong(): Int32 { Return 0; } "
                      "Function Main(): Int32 { Return 0; }\n")
    assert "[Package009]" in command(interpreter, source, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 19 packages, validators, publication and dead code checks passed")
