"""Integration checks for naming diagnostics in both public execution modes."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DRIVER = ROOT / "Bootstrap/Build.py"


def command(*args, status=0):
    result = subprocess.run([sys.executable, DRIVER, *args], capture_output=True, text=True)
    assert result.returncode == status, (args, result.returncode, result.stderr)
    return result.stderr


def warning_lines(stderr):
    return [line for line in stderr.splitlines() if "warning [03." in line]


def exercise(root):
    source = root / "app_sources" / "bad_name.test.rx"
    source.parent.mkdir()
    (root / "App.rxp").write_text("Project bad_project {}")
    source.write_text("""extern Function c_SYMBOL(BadParam: Int32): Int32;
[ExternalName] Function external_hook(value: Int32): Int32 { Return value; }
function get_cfg(First_value: Int32): Int32 {
    var Bad_value = First_value;
    return external_hook(Bad_value);
}
Function Main(): Int32 { Return get_cfg(42); }
""")
    app = root / "app.exe"
    for options in [[], ["--edition1-seed"]]:
        native = warning_lines(command("compile", source, app, *options))
        interpreted = warning_lines(command("interpret", source, *options, status=42))
        assert native == interpreted, (native, interpreted)
        assert subprocess.run([app]).returncode == 42
        for rule in ["01", "03", "07", "08", "11", "12", "16"]:
            assert any("[03." + rule + "]" in line for line in native), (rule, native)
        for text in ["c_SYMBOL", "external_hook"]:
            assert all(text not in line for line in native), native
        assert any(":3:10:" in line and "get_cfg" in line for line in native)

    clean = root / "Sample.test.rx"
    (root / "App.rxp").write_text("Project NetworkTools {}")
    clean.write_text("""Function ReadHTTPStatus(httpCode: Int32): Int32 { Return httpCode; }
Function Main(): Int32 { Return ReadHTTPStatus(42); }
""")
    assert not warning_lines(command("interpret", clean, status=42))

    packages = root / "Packages"
    packages.mkdir()
    (packages / "NetTools.rx").write_text("Const maskValue = 42;")
    clean.write_text("Import NetTools; Function Main(): Int32 { Return maskValue; }")
    warnings = command("interpret", clean, "--edition1-seed", status=42)
    assert re.search(r"NetTools\.rx:1:7: warning \[03.10\]", warnings), warnings
    clean.write_text(clean.read_text().replace("NetTools", "netTools"))
    rejected = command("interpret", clean, "--edition1-seed", status=1)
    assert "exact spelling" in rejected and "[03.05]" in rejected and "[03.18]" in rejected
    clean.write_text("Function Main(): Int32 { Var code = 1; Return Code; }")
    for mode in ["compile", "interpret"]:
        args = [app] if mode == "compile" else []
        error = command(mode, clean, *args, "--edition1-seed", status=1)
        assert "unknown value 'Code'" in error and "[03.18]" in error

    clean.write_text("""Class bad_type {
Var Bad_field: Int32;
Function read_code(): Int32 { Return Bad_field; }
}
Function identity<t>(value: t): t { Return value; }
Function Main(): Int32 { Return identity<Int32>(bad_type(42).read_code()); }
""")
    output = command("interpret", clean, "--edition1-seed", status=42)
    for rule in ["02", "03", "04", "09"]:
        assert "[03." + rule + "]" in output, output

    # The naming phase precedes grammar support for these later-phase declarations.
    clean.write_text("""Namespace bad_space {
Struct bad_struct { Var Bad_field: Int32; }
Interface bad_interface {}
Enum bad_enum { bad_member, OtherMember }
@bad_attribute Property bad_property: Int32;
Constructor(Bad_parameter: Int32) {}
Asm { var bad_assembly; Function bad_instruction() }
Function Z(): Int32 { Return 0; }
}
""")
    diagnostics = command("interpret", clean, "--edition1-seed", status=1)
    for name in ["bad_space", "bad_struct", "bad_interface", "bad_enum", "bad_member",
                 "bad_attribute", "bad_property", "Bad_parameter", "Bad_field", "'Z'"]:
        assert name in "\n".join(warning_lines(diagnostics)), (name, diagnostics)
    assert "bad_instruction" not in diagnostics and "bad_assembly" not in diagnostics
    for abbreviation in ["Var", "Const", "Mut", "Ref", "Ptr", "Async", "Struct", "Enum",
                         "Extern", "Asm", "Int", "UInt", "Bool", "Char", "LLVM", "HTTP", "SIMD"]:
        clean.write_text(f"Function Read{abbreviation}(): Int32 {{ Return 42; }}\n"
                         f"Function Main(): Int32 {{ Return Read{abbreviation}(); }}")
        assert not warning_lines(command("interpret", clean, status=42))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        exercise(Path(temp))
    print("Compiler and interpreter naming checks passed")
