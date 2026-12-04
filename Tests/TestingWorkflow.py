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
    declared = write(work / "Declarations/Native.test.rx", at + "Function Increment\n"
                     "LanguageProfile Kernel; Import Syntax Robix.Language.Testing.{Test}; "
                     "Test { Return Increment(41) - 42; } Test {}")
    assert results(declared)[declared.name]["execution"] == "Passed"
    unavailable = write(work / "Declarations/Inactive.test.rx", "LanguageProfile Kernel; Test {}")
    assert "Syntax005" in results(unavailable, status=1)[unavailable.name]["details"]
    invalid = write(work / "Declarations/Invalid.rx", "Test {}")
    assert "Test001" in results(invalid, status=1, flags=("--VerifyOnly",))[invalid.name]["details"]
    named = write(work / "Declarations/Named.test.rx", 'Test "first case" {} Test "failed case" { Panic; }')
    assert "Test failed case" in results(named, status=1)[named.name]["details"]
    named.write_text('Test "same" {} Test "same" {}', encoding="ascii")
    assert "Test002" in results(named, status=1)[named.name]["details"]
    inputs = write(work / "Declarations/Inputs.test.rx",
                   'Test "uses input" { Input { Var starting = Own(42); } Return ReadCell(starting) - 42; }')
    assert results(inputs)[inputs.name]["execution"] == "Passed"
    inputs.write_text('Test { Input { Return 0; } }', encoding="ascii")
    assert "Test003" in results(inputs, status=1)[inputs.name]["details"]
    process = write(work / "Declarations/Processing.test.rx",
                    'Test { Input { Var value = 20; } Processing { Var total = value + 22; } Return total - 42; }')
    assert results(process)[process.name]["execution"] == "Passed"
    process.write_text('Test { Processing {} Input {} }', encoding="ascii")
    assert "Test003" in results(process, status=1)[process.name]["details"]
    expected = write(work / "Declarations/Expect.test.rx",
                     '// TestKind Conformance\nTest "total" { Input { Var seed = 40; } '
                     'Processing { Var value = seed + 2; } Expect { value == 42; value > 0; } }')
    assert results(expected)[expected.name]["execution"] == "Passed"
    expected.write_text('Test "total" { Expect { False; True; } }', encoding="ascii")
    assert "TestExpectationFailed" in results(expected, status=1)[expected.name]["details"]
    write(work / "Declarations/Packages/Recoverable.rx", (ROOT / "Packages/Recoverable.rx").read_text(encoding="ascii"))
    failure = write(work / "Declarations/Error.test.rx", """Import Recoverable;
Enum Status { Broken, Unknown }
Test { Processing { Var failed = ResultVoid<Status>(False, Status.Broken); }
       Expect { Error(failed, Status.Broken); } }
""")
    assert results(failure)[failure.name]["execution"] == "Passed"
    failure.write_text(failure.read_text().replace("Error(failed, Status.Broken)", "Error(failed, Status.Unknown)"), encoding="ascii")
    assert "TestExpectationFailed" in results(failure, status=1)[failure.name]["details"]
    exceptions = write(work / "Declarations/Exception.test.rx", """Enum Failure { Broken, Unknown }
Function BreakIt(): Void Throws Failure { Throw Failure.Broken; }
Test { Expect { Exception(Failure.Broken) { BreakIt(); }; } }
""")
    assert results(exceptions)[exceptions.name]["execution"] == "Passed"
    positive = exceptions.read_text()
    for broken in (positive.replace("Exception(Failure.Broken)", "Exception(Failure.Unknown)"),
                   positive.replace("{ BreakIt(); }", "{}")):
        exceptions.write_text(broken, encoding="ascii")
        assert "TestExpectationFailed" in results(exceptions, status=1)[exceptions.name]["details"]
    check = write(work / "Declarations/Diagnostic.test.rx",
                  "// TestDiagnostic Error Type001\nFunction Main(): Int32 => True;")
    assert results(check)[check.name]["execution"] == "Passed"
    check.write_text("// TestDiagnostic Error Name002\nFunction Main(): Int32 => True;", encoding="ascii")
    assert "Missing expected diagnostic Error Name002" in results(check, status=1)[check.name]["details"]
    check.write_text("// TestDiagnostic Warning Growth004\nTest { Var unused = Own(1); }", encoding="ascii")
    assert results(check)[check.name]["execution"] == "Passed"
    leak = write(work / "Declarations/Leak.test.rx",
                 "// TestNoLeaks\n// TestKind Conformance\nTest { Input { Var owner = Own(42); } Expect { ReadCell(owner) == 42; } }")
    assert results(leak)[leak.name]["execution"] == "Passed"
    leak.write_text("// TestNoLeaks\nTest { Var owner = Allocate(42); }", encoding="ascii")
    assert "Ownership002" in results(leak, status=1)[leak.name]["details"]
    limits = write(work / "Declarations/Limits.test.rx", "// TestHeapBytes 8\n// TestAllocations 2\n"
                   "Test { Var first = Own(20); Var second = Own(22); Return ReadCell(first) + ReadCell(second) - 42; }")
    assert results(limits)[limits.name]["execution"] == "Passed"
    permitted = limits.read_text()
    for changed, message in ((permitted.replace("TestHeapBytes 8", "TestHeapBytes 7"), "Exceeded TestHeapBytes"),
                             (permitted.replace("TestAllocations 2", "TestAllocations 1"), "Exceeded TestAllocations")):
        limits.write_text(changed, encoding="ascii")
        assert message in results(limits, status=1)[limits.name]["details"]
    fixture = ('Test "fixture" { Setup { Var input = 40; } '
               'Teardown { If (input != 40) { Panic; } } '
               'Input { Var delta = 2; } Processing { Var total = input + delta; } Expect { total == 42; } }')
    lifecycle = write(work / "Declarations/Fixture.test.rx", fixture)
    assert results(lifecycle)[lifecycle.name]["execution"] == "Passed"
    lifecycle.write_text(fixture.replace("input != 40", "input == 40"), encoding="ascii")
    assert "Panic" in results(lifecycle, status=1)[lifecycle.name]["details"]
    parameterized = 'Test "positive" (value: Int32 In [1, 21 * 2, 99]) { Expect { value > 0; } }'
    table = write(work / "Declarations/Table.test.rx", parameterized)
    assert results(table)[table.name]["execution"] == "Passed"
    table.write_text(parameterized.replace("21 * 2", "0"), encoding="ascii")
    assert "TestExpectationFailed" in results(table, status=1)[table.name]["details"]
    assert results(other, flags=("--VerifyOnly",))[other.name]["verification"] == "Passed"
    verified = results(other, flags=("--VerifyOnly",))[other.name]
    assert not verified["verification_cached"] and verified["execution"] == "Skipped"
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
    artifact = work / "Build" / "Suite" / target / ("Suite" + EXT)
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
