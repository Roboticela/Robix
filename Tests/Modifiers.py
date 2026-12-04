"""Check contextual modifiers and visibility in both verified tool entry points."""
from pathlib import Path
import os
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"
    repository = work / "Packages"
    package = repository / "Acme" / "Model.rx"
    package.parent.mkdir(parents=True)
    package.write_text('''Package Acme.Model Version "1.0.0" Edition "1";
Internal Const LIMIT = 40;
Public Class Parent {
    Protected Var amount: Int32;
    Internal Function PackageOnly(): Int32 { Return amount; }
    Protected Virtual Function Scale(value: Int32): Int32 { Return amount + value; }
}
Public Class Item: Parent {
    Protected Override Function Scale(value: Int32): Int32 { Return Base.Scale(value) + 1; }
    Public Function Read(): Int32 { Return This.Scale(1); }
}
Function Make(): Int32 { Return Item(LIMIT).Read(); }
''', encoding="ascii")

    def run(tool, *args, status=0, message=None):
        result = subprocess.run([tool, source, *args], capture_output=True, text=True, timeout=35)
        assert result.returncode == status, (result.args, result.returncode, result.stderr)
        if message:
            assert message in result.stderr, result.stderr

    source.write_text('''Import Acme.Model.{Make};
Function Set(value: Int32, Variadic extras: Int32): Int32 {
    Return value + ArgumentCount(extras);
}
Function Main(): Int32 { Return Set(Make()); }
''', encoding="ascii")
    run(interpreter, status=42)

    for text, code in (
        ("Import Acme.Model.{LIMIT};", "Package012"),
        ("Import Acme.Model.{Item}; Function Main(): Int32 => Item(42).amount;", "Modifier004"),
        ("Import Acme.Model.{Item}; Function Main(): Int32 => Item(42).PackageOnly();", "Modifier004"),
        ("Class Item { Public Private Function Read(): Int32 { Return 1; } }", "Modifier002"),
        ("Class Item { Static Static Function Read(): Int32 { Return 1; } }", "Modifier001"),
        ("Class Item { Static Public Function Read(): Int32 { Return 1; } }", "Modifier003"),
        ("Abstract Sealed Class Item {}", "Modifier002"),
        ("Partial Class Item {}", "Modifier005"),
        ("Function Main(): Int32 { Mut Mut Var value = 1; Return value; }", "Modifier001"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, "--Verify", status=1, message=code)

    source.write_text('''Class Item {
    Property Value: Int32 { get { Return 42; } }
}
Function Main(): Int32 { Return Item().Value; }
''', encoding="ascii")
    for tool in (compiler, interpreter):
        run(tool, "--Verify", message="03.01")


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.06 contextual modifiers and visibility passed")
