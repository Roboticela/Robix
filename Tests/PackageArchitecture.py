"""Exercise the managed package lifecycle and constrained compiler extensions."""
import json
from pathlib import Path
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
""", encoding="ascii")
    source.write_text("""Import Acme.Policy;
[Compact] Function Measure(): Int32 { Return 42; }
Function Main(): Int32 { Return Measure(); }
""")
    assert "[Package007]" in command(interpreter, source, "--PackageRoot", repo, status=1).stderr
    trust = ("--TrustPackage", "Acme.Policy")
    command(interpreter, source, "--PackageRoot", repo, *trust, status=42)
    policy.write_text(policy.read_text().replace("StackLimit(1024)", "StackLimit(1)"))
    assert "local stack budget exceeded" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr
    policy.write_text(policy.read_text().replace("StackLimit(1)", "StackLimit(1024)") +
                      "[SuppressSafety] Function Forged(): Int32 { Return 0; }\n")
    assert "[Safety001]" in command(compiler, source, "--PackageRoot", repo, *trust, "--Verify", status=1).stderr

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
    assert available == {"Robix.Core", "Robix.Language", "Robix.Memory"}
    for package in sorted(available):
        name = package.split(".")[-1]
        checked = command(*build, "package-check", ROOT / f"Packages/Builtin/Robix/{name}.rxp", "--Rounds", "1")
        assert "Memory growth" in checked.stderr and "median" in checked.stdout

    source.write_text("Import Robix.Language; [Predicate] Function Wrong(): Int32 { Return 0; } "
                      "Function Main(): Int32 { Return 0; }\n")
    assert "[Package009]" in command(interpreter, source, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 19 packages, validators, publication and dead code checks passed")
