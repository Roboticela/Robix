"""Verify shared diagnostic records and exception execution in both tools."""
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def launch(*args, status):
    result = subprocess.run(args, capture_output=True, text=True, timeout=30)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def verify(compiler, interpreter, work):
    packages = work / "Packages"
    packages.mkdir(parents=True)
    shutil.copyfile(ROOT / "Packages/Recoverable.rx", packages / "Recoverable.rx")
    (packages / "Advisory.rx").write_text(
        'Diagnostic Migration = Suggestion, "Use the checked operation.";\nSyntax When = If;\n',
        encoding="utf-8")
    source = work / "Checks.rx"

    def checked_diagnostic(text, code):
        source.write_text(text, encoding="utf-8")
        outputs = [launch(tool, source, "--Verify", "--Json", "--Color", "Always", status=1)
                   for tool in (compiler, interpreter)]
        assert all("\x1b" not in output.stderr for output in outputs)
        records, interpreted = [[json.loads(line) for line in output.stderr.splitlines()] for output in outputs]
        assert [record for record in records if record["Code"] != "Exit001"] == interpreted
        errors = [record for record in records if record["Severity"] == "Error"]
        assert [error["Code"] for error in errors] == [code], records
        return errors[0]

    mismatch = 'Function Main(): Int32 {\n    Return True;\n}\n'
    diagnostic = checked_diagnostic(mismatch, "Type001")
    invalid_ir = work / "Invalid.ll"
    launch(compiler, source, invalid_ir, "--Emit", "IR", status=1)
    assert not invalid_ir.exists()
    assert [diagnostic[key] for key in ("Expected", "Actual")] == ["Int32", "Bool"]
    assert diagnostic["Location"] == {
        "File": diagnostic["Location"]["File"], "Line": 2, "Column": 12, "EndLine": 2, "EndColumn": 16,
        "ByteStart": source.read_bytes().index(b"True"), "ByteEnd": source.read_bytes().index(b"True") + 4,
        "DisplayColumn": 12, "EndDisplayColumn": 16}
    assert diagnostic["Location"]["File"].endswith("Checks.rx")
    colored = launch(compiler, source, "--Verify", "--Color", "Always", status=1).stderr
    assert "\x1b[96mTrue" in colored and "^^^^" in colored

    secret = "redaction-test-payload"
    checked_diagnostic(f'Function Main(): Int32 {{ Return "{secret}"; }}', "Type001")
    plain = launch(compiler, source, "--Verify", "--Color", "Never", status=1).stderr
    assert secret not in plain and "*" * len(secret) in plain

    syntax = checked_diagnostic("Function Main(): Int32 { Return 0 }", "Syntax001")
    assert syntax["Expected"] == ";" and syntax["Actual"] == "}" and syntax["Suggestion"]
    mapped = checked_diagnostic("Import Advisory;\nFunction Main(): Int32 { When (42) {} Return 0; }", "Type001")
    assert any(item["Location"]["File"].endswith("Advisory.rx") for item in mapped["Related"])
    assert mapped["Location"]["Line"] == 2
    released = checked_diagnostic(
        "Function Main(): Int32 {\n    Var cell = Allocate(42);\n    Release(cell);\n    Return ReadCell(cell);\n}",
        "Ownership001")
    assert [item["Location"]["Line"] for item in released["Related"]] == [2, 3]
    checked_diagnostic("[SuppressSafety] Function Main(): Int32 { Return 0; }", "Safety001")
    checked_diagnostic("""Enum Failure { Missing }
Function Read(): Int32 Throws Failure { Throw Failure.Missing; }
Function Main(): Int32 { Return Read(); }
""", "Exception003")

    source.write_text("""Import Recoverable;
Import Advisory;
Enum LookupError { Missing, Invalid }
Class Guard {
    Private Var destination: Ptr;
    Private Var digit: Int32;
    Constructor(address: Ptr, value: Int32) { Return Fields(address, value); }
    Destructor() {
        Unsafe(Store(destination, Unsafe(Load(destination)) * 10 + digit));
        Return;
    }
}
Function Fail(address: Ptr): Int32 Throws LookupError {
    Var first = Guard(address, 2);
    Var second = Guard(address, 4);
    Throw LookupError.Missing;
}
Function Forward(address: Ptr): Int32 Throws LookupError {
    Return Fail(address);
}
Function Main(): Int32 {
    Report Advisory.Migration;
    Var data = Buffer(1);
    Var address = Unsafe(BufferAddress(data));
    Var absent = Option<Int32>(False, 0);
    If (absent.Present) { Return 1; }
    Try {
        Var unneeded = Forward(address);
        Return unneeded;
    } Catch (failure: LookupError) {
        Var result = Result<Int32, LookupError>(False, 0, failure);
        If (result.Succeeded) { Return result.Value(); }
        If (result.Error() == LookupError.Missing) { Return BufferRead(data, 0); }
    }
    Return 3;
}
""", encoding="utf-8")
    observed = launch(interpreter, source, "--Json", status=42)
    assert any(record["Code"] == "Advisory.Migration" and record["Severity"] == "Suggestion"
               for record in map(json.loads, observed.stderr.splitlines()))
    artifact = work / ("Program" + interpreter.suffix)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)

    source.write_text('''Import Recoverable;
Enum Failure { Missing, Invalid }
Function Update(ok: Bool): ResultVoid<Failure> {
    Return ResultVoid<Failure>(ok, Failure.Missing);
}
Function Follow(ok: Bool): ResultVoid<Failure> {
    PropagateFailure(Update(ok));
    Return ResultVoid<Failure>(True, Failure.Invalid);
}
Function Main(): Int32 {
    If (!Follow(True).Succeeded) { Return 1; }
    Var result = Follow(False);
    If (!result.Succeeded && result.Error() == Failure.Missing) { Return 42; }
    Return 2;
}
''', encoding="ascii")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)

    checked_diagnostic("Function Main(): Int32 { PropagateFailure(42); Return 0; }", "Result001")

    source.write_text('''Import Recoverable;
Enum Failure { Broken }
Function Read(ok: Bool): Result<Int32, Failure> { Return Result<Int32, Failure>(ok, 21, Failure.Broken); }
Function Forward(ok: Bool): Result<Int32, Failure> {
    Var value = (Read(ok) As Result<Int32, Failure>)?;
    Var optional: Int32? = Some(value);
    Return Result<Int32, Failure>(True, (optional ?? 0) + value, Failure.Broken);
}
Function Main(): Int32 {
    If (Forward(False).Succeeded) { Return 1; }
    Return Forward(True).Value();
}
''', encoding="ascii")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    checked_diagnostic("Function Main(): Int32 { Return 42?; }", "Result002")
    nullable = checked_diagnostic("Function Main(): Int32 { Var maybe: Int32? = Null; Return maybe?; }", "Result002")
    assert "nullable value" in nullable["Suggestion"]
    checked_diagnostic("Function Main(): Int32 { Var value: Int32?? = Null; Return 0; }", "Type004")
    source.write_text('''Import Recoverable;
Enum Failure { Broken }
Function Update(): ResultVoid<Failure> { Return ResultVoid<Failure>(False, Failure.Broken); }
Function Main(): Int32 { Update(); Return 42; }
''', encoding="ascii")
    for tool in compiler, interpreter:
        discarded = launch(tool, source, "--Verify", "--Json", status=0)
        records = [json.loads(line) for line in discarded.stderr.splitlines()]
        assert [record["Severity"] for record in records if record["Code"] == "Result003"] == ["Warning"]

    source.write_text('''Import Robix.Core.{Exception};
Class ConfigurationError: Exception {
    Function Code(): Int32 { Return 42; }
    Function Message(): String { Return String("missing configuration"); }
}
Function Open(): Int32 Throws ConfigurationError { Throw ConfigurationError(); }
Function Main(): Int32 {
    Try { Return Open(); } Catch (failure: ConfigurationError) { Return failure.Code(); }
    Return 1;
}
''', encoding="ascii")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    checked_diagnostic("Class Failure {} Function Main(): Int32 { Throw Failure(); }", "Exception001")

    source.write_text('''Enum Failure { Interrupted }
Function Read(address: Ptr): Int32 {
    Try { Return 1; } Finally { Unsafe(Store(address, Unsafe(Load(address)) + 1)); }
    Return 0;
}
Function Main(): Int32 {
    Var storage = Buffer(1);
    BufferWrite(storage, 0, 38);
    Var address = Unsafe(BufferAddress(storage));
    Try { Throw Failure.Interrupted; }
    Catch (failure: Failure) { Unsafe(Store(address, Unsafe(Load(address)) + 1)); }
    Finally { Unsafe(Store(address, Unsafe(Load(address)) + 1)); }
    While (True) {
        Try { Break; } Finally { Unsafe(Store(address, Unsafe(Load(address)) + 1)); }
    }
    If (Read(address) != 1) { Return 0; }
    Return BufferRead(storage, 0);
}
''', encoding="ascii")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    checked_diagnostic("Function Main(): Int32 { Try {} Finally { Return; } Return 0; }", "Cleanup001")

    checked_diagnostic("Function Main(): Int32 { Rethrow; }", "Exception002")
    source.write_text("""LanguageProfile Kernel;
Import Syntax Robix.Language.Exceptions.{Try, Catch, Throw, Rethrow};
Import Syntax Robix.Language.DataTypes.{Enum};
Enum Failure { Retry, Other }
Function Main(): Int32 {
    Try {
        Try { Throw Failure.Retry; } Catch (inner: Failure) { Rethrow; }
    } Catch (outer: Failure) {
        If (outer == Failure.Retry) { Return 42; }
    }
    Return 1;
}
""", encoding="utf-8")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)

    source.write_text("""Function Stop(): Int32 {
    Panic;
}
Function Main(): Int32 { Return Stop(); }
""", encoding="utf-8")
    failure = launch(interpreter, source, "--Json", status=1)
    records = [json.loads(line) for line in failure.stderr.splitlines()]
    assert len(records) == 1, records
    fatal = records[0]
    assert fatal["Code"] == "Panic001" and fatal["Severity"] == "Fatal"
    assert fatal["Location"]["Line"] == 2
    assert [related["Message"] for related in fatal["Related"]] == ["In Stop", "In Main"]

    contract = """LanguageProfile Kernel;
Import Syntax Robix.Language.Contracts.{Requires};
Function Limit(value: Int32): Int32 Requires (value > 0) { Return value; }
Function Main(): Int32 => Limit(42);
"""
    source.write_text(contract, encoding="utf-8")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    source.write_text(contract.replace("Limit(42)", "Limit(0)"), encoding="utf-8")
    failure = launch(interpreter, source, "--Json", status=1)
    assert "RequiresFailed" in failure.stderr
    checked_diagnostic(contract.replace("value > 0", "value"), "Type001")
    checked_diagnostic(contract.replace("Import Syntax Robix.Language.Contracts.{Requires};", ""), "Syntax005")
    postcondition = """LanguageProfile Kernel;
Import Syntax Robix.Language.Contracts.{Requires, Ensures};
Function AddOne(Mut value: Int32): Int32 Requires (value > 0) Ensures (Result == value + 1) {
    value += 1;
    If (value == 42) { Return value; }
    Return value;
}
Function Main(): Int32 Ensures (Result == 42) => AddOne(41);
"""
    source.write_text(postcondition, encoding="utf-8")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    source.write_text(postcondition.replace("Result == value + 1", "Result == value + 2"), encoding="utf-8")
    assert "EnsuresFailed" in launch(interpreter, source, "--Json", status=1).stderr
    checked_diagnostic(postcondition.replace("Result == 42", "Result"), "Type001")
    invariant = """LanguageProfile Kernel;
Import Syntax Robix.Language.Contracts.{Invariant};
Class Base {
    Mut Var number: Int32;
    Invariant (number > 0);
}
Class Bounded: Base {
    Var maximum: Int32;
    Invariant (number <= maximum);
}
Function Main(): Int32 {
    Mut Var value = Bounded(1, 42);
    value.number = 42;
    Return value.number;
}
"""
    source.write_text(invariant, encoding="utf-8")
    launch(interpreter, source, status=42)
    launch(compiler, source, artifact, status=0)
    launch(artifact, status=42)
    for changed in (invariant.replace("Bounded(1, 42)", "Bounded(0, 42)"),
                    invariant.replace("value.number = 42", "value.number = 43")):
        source.write_text(changed, encoding="utf-8")
        assert "InvariantFailed" in launch(interpreter, source, "--Json", status=1).stderr
    checked_diagnostic(invariant.replace("value.number = 42;", "Var loan = MutRef(value.number);"), "Contract002")
    limit = checked_diagnostic("Function Main(): Int32 => 42; MemoryBudget Main = 1;", "Growth006")
    assert "limit 1" in limit["Message"]
    checked_diagnostic("Function Main(): Int32 { Var value = Own(1); Return ReadCell(value); } "
                       "MemoryEffect Main = NoAllocation;", "Growth008")
    unsafe = checked_diagnostic("Function Main(): Int32 { Var values = Buffer(1); "
                                "Return Load(Unsafe(BufferAddress(values))); }", "Unsafe001")
    assert "Unsafe" in unsafe["Suggestion"] and unsafe["Location"]["Line"] == 1
    assert unsafe["Specification"] == {"Section": "2.35", "Document": "Documentation/Specification/NativeAccess.md"}
    assert unsafe["CodeStatus"] == "Provisional"
    registry = launch(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", compiler.parent,
                      "diagnostic-registry", status=0)
    families = [json.loads(line) for line in registry.stdout.splitlines()]
    assert len({entry["Family"] for entry in families}) == len(families)
    assert all(entry["CodeStatus"] == "Provisional" and entry["ReconciliationPhase"] == 5 and
               (ROOT / entry["Document"]).is_file() for entry in families)
    checked_diagnostic("Function Main(): Int32 { Var values = Buffer(1); "
                       "Store(Unsafe(BufferAddress(values)), 42); Return 0; }", "Unsafe001")
    checked_diagnostic("Function Main(): Int32 { Var values = Buffer(1); "
                       "Return Unsafe(AtomicLoad(Unsafe(BufferAddress(values)))); }", "Unsafe002")
    source.write_text("Function Main(): Int32 {\nVar first = 20\nVar second = 22\nReturn first + second;\n}\n",
                      encoding="utf-8")
    for tool in (compiler, interpreter):
        failed = launch(tool, source, "--Verify", "--Json", status=1)
        errors = [entry for entry in map(json.loads, failed.stderr.splitlines()) if entry["Severity"] == "Error"]
        assert [(entry["Code"], entry["Location"]["Line"]) for entry in errors] == [("Syntax001", 3), ("Syntax001", 4)]
        assert all("semicolon" in entry["Suggestion"] for entry in errors)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 17 diagnostics and typed exception checks passed")
