"""Verify package preambles and import lookup through both execution tools."""
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    repository = work / "Repository"
    author = work / "Author"
    author.mkdir(parents=True)
    source = work / "App.rx"
    compiler, interpreter = (build / (name + EXT) for name in ("Robixc", "Robix"))

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=45)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    def write(path, code):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(code, encoding="ascii")

    def header(name, version="1.0.0"):
        return f'Package {name} Version "{version}" Edition "1";\n'

    def package(name, code):
        path = repository.joinpath(*name.split(".")).with_suffix(".rx")
        write(path, header(name) + code)
        return path

    def application(imports, expression, declarations=""):
        write(source, imports + "\n" + declarations + f"\nFunction Main(): Int32 {{ Return {expression}; }}\n")

    def interpreted(status=42, repo=repository):
        run(interpreter, source, "--PackageRoot", repo, status=status)

    def rejected(code):
        for tool in (compiler, interpreter):
            result = run(tool, source, "--PackageRoot", repository, "--Verify", status=1)
            assert code in result.stderr, result.stderr

    entry = package("Acme.Tools", """Source "Values.rx";
Namespace Numbers { Module Arithmetic {
    Function Pick(): Int32 { Return Answer(); }
} }
""")
    part = entry.with_name("Values.rx")
    fragment = """Private Const SEED = 40;
Private Function Hidden(): Int32 { Return SEED; }
Function Answer(): Int32 { Return Hidden() + 2; }
Function Sink(value: Int32): Void { Return; }
"""
    write(part, header("Acme.Tools") + fragment)

    application('Import Acme.Tools Version "^1.0.0" As Tools;\nImport Acme.Tools As Tools;',
                "Tools.Numbers.Arithmetic.Pick()")
    interpreted()
    binary = work / ("App" + EXT)
    run(compiler, source, binary, "--PackageRoot", repository)
    run(binary, status=42)

    application("Import Acme.Tools.{Numbers.Arithmetic.Pick, Sink};", "Pick()",
                "Function Touch(): Void { Sink(42); Return; }")
    interpreted()
    application("Import Acme.Tools.*;\nImport Acme.Tools.{Answer};", "Answer()")
    interpreted()
    application("Import Acme.Tools.*;", "Pick()")
    rejected("Pick")
    application("Import Acme.Tools.{Answer};", "Acme.Tools.Answer()")
    rejected("[Package012]")
    application("Import Acme.Tools As Tools;", "Acme.Tools.Answer()")
    rejected("[Package012]")
    for imports, expression in (
        ("Import Acme.Tools;", "Acme.Tools.Hidden()"),
        ("Import Acme.Tools.{Hidden};", "0"),
        ("Import Acme.Tools As Tools;", "Tools.Hidden()"),
    ):
        application(imports, expression)
        rejected("[Package012]")

    package("Acme.Other", "Function Answer(): Int32 { Return 1; }")
    application("Import Acme.Tools.*; Import Acme.Other.{Answer};", "Answer()")
    rejected("Acme.Other.Answer, Acme.Tools.Answer")
    application("Import Acme.Tools.*; Import Acme.Other.{Answer};", "Answer()",
                "Function Answer(): Int32 { Return 42; }")
    interpreted()
    application("Import Acme.Tools As Tools; Import Acme.Other As Tools;", "0")
    rejected("[Package011]")

    package("Acme.Middle", "Import Acme.Tools; Function Read(): Int32 { Return Acme.Tools.Answer(); }")
    application("Import Acme.Middle;", "Acme.Middle.Read()")
    interpreted()
    application("Import Acme.Middle;", "Acme.Tools.Answer()")
    rejected("[Package012]")
    write(repository / "Flat.rx", "Function FlatValue(): Int32 { Return 42; }")
    package("Acme.Boundary", "Function Read(): Int32 { Return FlatValue(); }")
    application("Import Flat; Import Acme.Boundary;", "Acme.Boundary.Read()")
    rejected("[Package012]")
    application("Import Acme.Missing;", "0")
    rejected("[Package005]")
    application("", "0", "Const VALUE = 1; Import Acme.Tools;")
    rejected("[Package010]")

    extension = """Extension Contract(NoAllocation, NoOwnership);
Private Function Select(value: Int32): Int32 { Return value; }
Syntax Choose = Select;
Syntax When = If;
Infix Function Next(left: Int32, right: Int32): Int32 { Return right; }
"""
    package("Acme.Forms", extension)
    application("Import Syntax /* fixed grammar */ Acme.Forms.{Choose};", "Choose(42)")
    interpreted()
    application("Import Syntax Acme.Forms;", "1 Next Choose(42)")
    interpreted()
    application("Import Syntax Acme.Forms.{Choose};", "1 Next 42")
    rejected("Next")
    application("Import Acme.Forms;", "Choose(42)")
    rejected("Choose")
    application("Import Syntax Acme.Forms;", "Acme.Forms.Select(42)")
    rejected("[Package012]")
    application("Import Syntax Acme.Forms.{Missing};", "0")
    rejected("[Package013]")
    package("Acme.Dialect", extension.replace("Syntax When = If;", "Syntax When = While;"))
    application("Import Syntax Acme.Forms.{Choose}; Import Syntax Acme.Dialect.{Next};", "1 Next Choose(42)")
    interpreted()
    application("Import Syntax Acme.Forms; Import Syntax Acme.Dialect;", "0")
    rejected("[Package011]")

    package("Acme.First", "Import Syntax Acme.Second;")
    package("Acme.Second", "Import Acme.First;")
    application("Import Acme.First;", "0")
    rejected("Acme.First -> Acme.Second -> Acme.First")
    application("Import Acme.Tools;", "0")
    write(part, header("Acme.Tools", "2.0.0") + fragment)
    rejected("[Package004]")
    write(part, header("Acme.Other") + fragment)
    rejected("[Package003]")
    part.unlink()
    rejected("[Package015]")

    write(author / entry.name, entry.read_text(encoding="ascii"))
    write(author / part.name, header("Acme.Tools") + fragment)
    manifest = author / "Tools.rxp"
    write(manifest, 'Package Tools { Version = "1.0.0"; Entry = "Tools.rx"; }')
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    assert "Tools/Tools Built" in run(*cli, "build", manifest).stdout
    assert "Tools/Tools Cached" in run(*cli, "build", manifest).stdout
    write(author / part.name, header("Acme.Tools") + fragment + "\n")
    assert "Tools/Tools Built" in run(*cli, "build", manifest).stdout
    published = work / "Published"
    run(*cli, "publish", manifest, "--Repository", published)
    application("Import Acme.Tools;", "Acme.Tools.Answer()")
    interpreted(repo=published)
    versions = work / "Versions"
    run(*cli, "publish", manifest, "--Versioned", "--Repository", versions)
    assert len(list(versions.rglob("Package.rx"))) == 1
    write(author / entry.name, header("Acme.Tools") + 'Source "Values.rx";\n42; }')
    write(author / part.name, header("Acme.Tools") + "Function Answer(): Int32 { Return")
    run(*cli, "publish", manifest, "--Repository", work / "Invalid", status=1)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.11 package declarations, import lookup, and publication checks passed")
