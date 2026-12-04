"""Exercise the repository boundaries through both public tool entry points."""
import json
from pathlib import Path, PurePosixPath
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Repository
import ToolchainSource
from Formats import FormatError


def verify(build, work):
    work.mkdir()
    assert {"Compiler.rxp", "Interpreter.rxp", "Runtime.rxp"} <= set(ToolchainSource.check_layout(ROOT)["Projects"])
    assert Repository.development_root(ROOT / "Bootstrap") == ROOT
    assert Repository.bootstrap_output(ROOT, ROOT / "Build/Bootstrap") == ROOT / "Build/Bootstrap"
    for location in ("Bootstrap/Source", "Source/Compiler", "Native/LLVM"):
        try:
            Repository.bootstrap_output(ROOT, ROOT / location)
        except FormatError:
            continue
        raise AssertionError(f"bootstrap output accepted inside {location}")
    assert all((ROOT / path).is_file() for path in (
        "Bootstrap/Source/Compiler/Main.cpp", "Bootstrap/Source/Interpreter/Main.cpp",
        "Bootstrap/Source/Compiler/Driver.cpp", "Bootstrap/Source/Interpreter/Execution.cpp",
        "Bootstrap/Source/Shared/VerifiedFrontend.cpp", "Source/Compiler/Main.rx",
        "Native/LLVM/EmitObject.c", "Native/Runtime/InterpreterMemory.c",
    ))
    assert not any(path.suffix in {".cpp", ".c", ".h"} for path in (ROOT / "Source").rglob("*"))
    Repository.check_directory_names([PurePosixPath("Native/LLVM/EmitObject.c"),
                                      PurePosixPath("Packages/Acme.Tools/Entry.rx"),
                                      PurePosixPath(".github/workflows/Verify.yml"),
                                      PurePosixPath(".vscode/settings.json")])
    for directory in ("Source/lowercase", ".github/workflows/lowercase", "Source/.vscode"):
        try:
            Repository.check_directory_names([PurePosixPath(directory) / "Entry.rx"])
        except FormatError as error:
            assert directory in str(error) and "PascalCase" in str(error)
        else:
            raise AssertionError(f"accepted an unapproved managed directory {directory}")

    compiler, interpreter = (Layout.tool(build, name) for name in ("Robixc", "Robix"))

    def run(*arguments, status=0):
        result = subprocess.run(arguments, capture_output=True, text=True, timeout=45)
        assert result.returncode == status, (arguments, result.stdout, result.stderr)
        return result

    source = work / "Program.rx"
    source.write_text("Function Main(): Int32 { Return True; }", encoding="utf-8")
    diagnostics = []
    for tool in compiler, interpreter:
        result = run(tool, source, "--Verify", "--Json", status=1)
        diagnostics.append([entry for entry in map(json.loads, result.stderr.splitlines())
                            if entry["Severity"] == "Error"])
    assert diagnostics[0] and diagnostics[0] == diagnostics[1], diagnostics

    source.write_text("Function Main(): Int32 { Return 42; }", encoding="utf-8")
    executable = work / Layout.binary_name("Program")
    run(interpreter, source, status=42)
    run(compiler, source, executable)
    run(executable, status=42)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Repository source boundaries and public entry points passed")
