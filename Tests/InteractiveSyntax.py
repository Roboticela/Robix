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

    source = work / "Script.rx"
    output = work / ("Script" + suffix)
    source.write_text("Unsafe /* comment */ { Return 42; }", encoding="ascii")
    run(interpreter, source, "--Script", status=42)
    run(compiler, source, output, "--Script")
    run(output, status=42)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.47 interactive lexical completeness checks passed")
