"""Verify that public interpretation keeps the shared source and LLVM gates."""
import json
from pathlib import Path
import os
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"

    def run(*arguments, status=0):
        result = subprocess.run(arguments, capture_output=True, text=True, timeout=45)
        assert result.returncode == status, (arguments, result.returncode, result.stdout, result.stderr)
        return result

    for code, program in (
        ("Type001", "Function Main(): Int32 { Return True; }"),
        ("Ownership001", "Function Main(): Int32 { Var cell = Own(42); Var moved = Move(cell); Return ReadCell(cell); }"),
    ):
        source.write_text(program, encoding="utf-8")
        results = []
        for driver in compiler, interpreter:
            process = run(driver, source, "--Verify", "--Json", status=1)
            results.append([entry for entry in map(json.loads, process.stderr.splitlines())
                            if entry["Severity"] == "Error"])
        ordinary = run(interpreter, source, "--Json", status=1)
        assert results[0] == results[1] and any(row["Code"] == code for row in results[1]), results
        assert not ordinary.stdout and code in ordinary.stderr

    module = work / "Invalid.ll"
    module.write_text("define i32 @main() { ret i1 true }", encoding="utf-8")
    assert "requires --TrustIR" in run(interpreter, module, "--RunIR", status=1).stderr
    assert "result type" in run(interpreter, module, "--RunIR", "--TrustIR", status=1).stderr
    module.write_text("; robix.native.hardware\ndefine i32 @main() { ret i32 42 }", encoding="utf-8")
    assert "hardware operations require native execution" in run(interpreter, module, "--RunIR", "--TrustIR", status=1).stderr
    source.write_text("Function Main(): Int32 { Return 42; }", encoding="utf-8")
    assert "Exit001" in run(compiler, source, "--Verify", "--Json").stderr
    assert "Exit001" not in run(interpreter, source, "--Verify", "--Json").stderr
    assert "Exit001" not in run(interpreter, source, "--Json", status=42).stderr
    assert "unknown option --RawExitWarning" in run(interpreter, source, "--RawExitWarning", "On", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Shared verification and interpreter execution boundaries passed")
