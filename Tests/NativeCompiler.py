"""Check the public compiler's native artifact and diagnostics paths."""
from pathlib import Path
import os
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    windows = os.name == "nt"
    suffix = ".exe" if windows else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"
    executable = work / ("Program" + suffix)

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
        return result

    source.write_text("Function Answer(): Int32 { Return 42; }\n\n"
                      "Function Main(): Int32 { Return Answer(); }\n", encoding="utf-8")
    target = "WindowsX64" if windows else "LinuxX64"
    normal = run(compiler, source, executable, "--Target", target, "--Profile", "Release")
    assert "Exit001" in normal.stderr
    run(executable, status=42)
    assert "Exit001" not in run(interpreter, source, "--Verify").stderr
    assert "Exit001" not in run(compiler, source, "--Verify", "--RawExitWarning", "Off").stderr

    debug = work / ("Debug" + suffix)
    run(compiler, source, debug, "--DebugInfo", "--Profile", "Debug")
    debug_text = run("llvm-dwarfdump", "--debug-info", "--debug-line", debug).stdout
    assert all(entry in debug_text for entry in ("DW_TAG_subprogram", "Answer", "Program.rx"))
    run(debug, status=42)

    source.write_text("Function Main(): Int32 { Return True; }\n", encoding="utf-8")
    ir = work / "Rejected.ll"
    rejected = run(compiler, source, ir, "--Emit", "IR", "--RawExitWarning", "Off", status=1)
    assert "Type001" in rejected.stderr and "Exit001" not in rejected.stderr and not ir.exists()
    run(executable, status=42)

    source.write_text("Function Answer(): Int32 { Return 42; }\n", encoding="utf-8")
    library = work / ("Library.lib" if windows else "Library.a")
    run(compiler, source, library, "--Emit", "Static")
    assert "Robix.Answer" in run("llvm-nm", library).stdout
    shared = work / ("Library.dll" if windows else "Library.so")
    run(compiler, source, shared, "--Emit", "Shared")
    run(sys.executable, "-c", "import ctypes,sys; assert getattr(ctypes.CDLL(sys.argv[1]), 'Robix.Answer')() == 42", shared)


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Native compiler output, debug information, and warning checks passed")
