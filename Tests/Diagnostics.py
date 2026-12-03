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


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 17 diagnostics and typed exception checks passed")
