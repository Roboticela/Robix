"""Verify selective tests, dependency diagnostics, cache reuse and native pre-build checks."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
DRIVER = ROOT / "Bootstrap/Build.py"
EXT = ".exe" if os.name == "nt" else ""


def command(build, *args, status=0):
    result = subprocess.run([sys.executable, "-B", DRIVER, "--BuildDir", build, *args],
                            capture_output=True, text=True, timeout=90)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def write(path, source):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(source, encoding="ascii")
    return path


def verify(build, work):
    subject = write(work / "Source/Calculator.rx", """// A subject is verified separately from executing its tests.
Function Increment(value: Int32): Int32 { Return value + 1; }
Function Decrement(value: Int32): Int32 { Return value - 1; }
Class Counter {
    Var stored: Int32;
    Function Read(): Int32 { Return stored; }
}
Function Main(): Int32 { Return Increment(41); }
""")
    unit = work / "Unit"
    at = '// TestFor "../Source/Calculator.rx" '
    first = write(unit / "Increment.test.rx", at + "Function Increment\n// TestKind Regression\n"
                  "Function Main(): Int32 { Return Increment(41) - 42; }\n")
    other = write(unit / "Decrement.test.rx", at + "Function Decrement\n"
                  "Function Main(): Int32 { Return 5; }\n")
    method = write(unit / "Read.test.rx", at + "Method Counter.Read\n"
                   "Function Main(): Int32 { Var counter = Counter(42); Return counter.Read() - 42; }\n")
    class_case = write(unit / "Counter.test.rx", at + "Class Counter\n// TestKind Conformance\n"
                       "Function Main(): Int32 { Var counter = Counter(41); Return counter.Read() - 41; }\n")
    smoke = write(unit / "SubjectMain.test.rx", at + "Function Main\n"
                  "Function Main(): Int32 { Return SubjectMain() - 42; }\n")
    skip = write(unit / "Skip.test.rx", '// TestSkip "not applicable to this fixture"\nFunction Main(): Int32 { Return 6; }\n')
    memory = write(work / "Quality/Memory.test.rx", "// TestKind Memory\n// TestBudget 4096\n"
                   "Function Main(): Int32 { Var cell = Own(42); Return ReadCell(cell) - 42; }\n")
    benchmark = write(work / "Quality/Performance.test.rx", "// TestKind Performance\n// TestLimit 15000\n"
                      "Function Main(): Int32 { Return 0; }\n")

    manifest = write(work / "Suite.rxp", 'Project Suite { Entry = "Source/Calculator.rx"; '
                     'Test = "Unit/Increment.test.rx"; Test = "Unit/Decrement.test.rx"; '
                     'Test = "Unit/Read.test.rx"; Test = "Unit/Counter.test.rx"; '
                     'Test = "Unit/SubjectMain.test.rx"; }\n')

    def results(*paths, status=0, flags=()):
        observed = command(build, "test", *paths, "--Json", *flags, status=status)
        return {Path(record["path"]).name: record for record in map(json.loads, observed.stdout.splitlines())}

    only = results(subject, flags=("--Function", "Increment"))
    assert set(only) == {first.name} and only[first.name]["execution"] == "Passed", only
    assert results(subject, flags=("--Function", "Increment"))[first.name]["execution"] == "Cached"
    assert set(results(unit, flags=("--Method", "Counter.Read"))) == {method.name}
    assert set(results(subject, flags=("--Class", "Counter"))) == {class_case.name, method.name}
    assert results(smoke)[smoke.name]["execution"] == "Passed"
    assert results(other, status=5)[other.name]["execution"] == "Failed"
    assert results(other, flags=("--VerifyOnly",))[other.name]["verification"] == "Passed"
    verified = results(other, flags=("--VerifyOnly",))[other.name]
    assert verified["verification_cached"] and verified["execution"] == "Skipped"
    both = results(method, benchmark)
    assert all(record["verification"] == "Passed" for record in both.values())
    assert results(skip)[skip.name]["execution"] == "Skipped"
    scoped = results(unit, memory.parent, status=5, flags=("--Jobs", "2"))
    assert {first.name, other.name, method.name, class_case.name, memory.name, benchmark.name} <= scoped.keys()
    assert results(manifest, status=5)[other.name]["verification"] == "Passed"
    assert set(results(subject.parent, status=5)) == {first.name, other.name, method.name, class_case.name, smoke.name}

    standalone = work / "Standalone"
    provider = write(standalone / "Packages/Provider.rx",
                     "Function Answer(): Int32 { Return 42; }\n")
    imported = write(standalone / "ProviderCheck.test.rx",
                     "Import Provider; Function Main(): Int32 { Return Answer() - 42; }\n")
    independent = write(standalone / "Independent.test.rx", "Function Main(): Int32 { Return 0; }\n")
    invisible = write(standalone / "Packages/Provider.test.rx", "Function Main(): Int32 { Return 23; }\n")
    isolated = results(standalone)
    assert set(isolated) == {imported.name, independent.name}
    assert results(invisible, status=23)[invisible.name]["execution"] == "Failed"
    assert results(imported)[imported.name]["execution"] == "Cached"
    old = provider.read_bytes()
    provider.write_bytes(b"Function Answer(): Int32 { Return False; }\n")
    invalidated = results(imported, independent, status=1)
    assert invalidated[imported.name]["execution"] == "Blocked"
    assert invalidated[imported.name]["verification"] == "Failed" and "Provider.rx:1:" in invalidated[imported.name]["details"]
    assert invalidated[independent.name]["execution"] == "Cached"
    provider.write_bytes(old + b"// Changed only the imported source.\n")
    repaired = results(imported, independent)
    assert repaired[imported.name]["execution"] == "Passed" and repaired[independent.name]["execution"] == "Cached"

    target = "WindowsX64" if os.name == "nt" else "LinuxX64"
    artifact = work / "Build" / (f"Suite-{target}" + EXT)
    blocked = command(build, "build", manifest, status=1)
    assert "pre-build tests failed" in blocked.stderr and not artifact.exists()
    other.write_text(at + "Function Decrement\nFunction Main(): Int32 { Return Decrement(43) - 42; }\n",
                     encoding="ascii")
    command(build, "build", manifest)
    assert subprocess.run([artifact], check=False).returncode == 42

    standalone_source = write(standalone / "Plain.rx", "Function Main(): Int32 { Return 0; }\n")
    assert results(standalone_source)[standalone_source.name]["execution"] == "Skipped"
    assert results(standalone_source, flags=("--VerifyOnly",))[standalone_source.name]["verification"] == "Passed"


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 21 selective tests, dependency verification, caching and pre-build checks passed")
