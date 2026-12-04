"""Verify interactive trivia and script parsing through the public tools."""
import json
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))

    def run(*args, status=0, **options):
        result = subprocess.run(args, capture_output=True, text=True, timeout=45, **options)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    session = run(interpreter, "--Json", input=(
        "/* braces } ] and comment text\n"
        ":Cancel\n"
        "// unmatched delimiters } \"\n"
        "/* prefix */ Var seed = 40; // trailing brace {\n"
        ":Eval (seed + /* block on two lines\n"
        "*/ 2); // trailing quotation \"\n"
        ":Quit\n"
    ))
    assert not session.stderr, session.stderr
    events = {(event["Event"], event["Value"]) for event in map(json.loads, session.stdout.splitlines())}
    assert {("Cancelled", "Input cancelled"), ("Bound", "seed = 40"), ("Result", "42")} <= events
    exit_session = run(interpreter, "--Json", input=":Help\n:Exit\n:Eval 42\n")
    help_event, = map(json.loads, exit_session.stdout.splitlines())
    assert help_event["Event"] == "Help" and ":Exit" in help_event["Value"]
    assert not exit_session.stderr
    void = run(interpreter, "--Json", input=(
        "Function Finish(): Void { Return; }\n"
        ":Eval Finish()\n"
        ":Type Finish()\n"
        ":Eval 42\n"
        ":Quit\n"
    ))
    assert not void.stderr, void.stderr
    events = [(event["Event"], event["Value"]) for event in map(json.loads, void.stdout.splitlines())]
    assert [value for event, value in events if event == "Result"] == ["42"]
    assert ("Type", "Void") in events
    package_root = work / "Packages"
    package_file = package_root / "Acme" / "Syntax.rx"
    package_file.parent.mkdir(parents=True)
    package_file.write_text('Package Acme.Syntax Version "1.0.0" Edition "1";\n'
                            'Extension Contract(NoAllocation, NoOwnership);\n'
                            'Syntax Check = If; Pattern Brackets = "[", "]"; '
                            'Expand Answer = Brackets => Quote { 42 };', encoding="ascii")
    syntax = run(interpreter, "--Json", "--PackageRoot", package_root, input=(
        "Import Syntax Acme.Syntax.{Check, Answer};\n"
        "Check (True)\n"
        "{ }\n"
        ":Eval Answer\n"
        "[]\n"
        ":Quit\n"
    ))
    assert not syntax.stderr, syntax.stderr
    assert ("Result", "42") in [(event["Event"], event["Value"])
                                for event in map(json.loads, syntax.stdout.splitlines())]
    resources = run(interpreter, "--Json", input=(
        "Var cell = Own(40);\n"
        "WriteCell(cell, ReadCell(cell) + 2);\n"
        ":Eval ReadCell(cell)\n"
        ":Memory\n"
        ":Drop cell\n"
        "Var cell = Own(7);\n"
        ":Reset\n"
        "Var cell = Own(9);\n"
        ":Eval ReadCell(cell)\n"
        ":Quit\n"
    ))
    events = [(event["Event"], event["Value"]) for event in map(json.loads, resources.stdout.splitlines())]
    assert ("Bound", "cell = Own(40)") in events and ("Result", "42") in events
    assert any(event == "Memory" and "1 owned cells, 4 payload bytes" in value for event, value in events)
    assert ("Released", "cell") in events and ("Reset", "Session reset") in events and ("Result", "9") in events
    eof = run(interpreter, "--Json", input="Var cell = Own(42);\n")
    assert not eof.stderr, eof.stderr
    reported = run(interpreter, "--Json", input=(
        "Function Halt(): Int32 { Panic; }\n"
        ":Eval absent + 1\n"
        ":Eval Halt()\n"
        ":Quit\n"
    ))
    issues = list(map(json.loads, reported.stderr.splitlines()))
    assert any(issue["Code"] == "Source001" and issue["Location"]["File"] == "<interactive>" for issue in issues)
    assert any(issue["Code"] == "Panic001" and issue["Location"]["File"] == "<interactive>" for issue in issues)
    assert "Session.rx" not in reported.stderr

    source = work / "Script.rx"
    output = work / ("Script" + suffix)
    source.write_text("Unsafe /* comment */ { Return 42; }", encoding="ascii")
    run(interpreter, source, "--Script", status=42)
    run(compiler, source, output, "--Script")
    run(output, status=42)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.47 interactive lexical completeness checks passed")
