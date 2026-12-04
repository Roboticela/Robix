"""Check that the C++ seed accepts and rejects source before emitting LLVM."""
from pathlib import Path
import subprocess
import sys
import tempfile


def verify(seed):
    with tempfile.TemporaryDirectory(prefix="RobixSeedTest-") as directory:
        work = Path(directory)
        source = work / "Program.rx"
        module = work / "Program.ll"
        source.write_text("Function Main(): Int32 { Return 42; }", encoding="utf-8")
        subprocess.run([seed, source, module], check=True, timeout=30)
        assert "ret i32 42" in module.read_text(encoding="utf-8")

        rejected = work / "Rejected.ll"
        source.write_text("Function Main(): Int32 { Return True; }", encoding="utf-8")
        result = subprocess.run([seed, source, rejected], capture_output=True, text=True, timeout=30)
        assert result.returncode == 1 and "Int32" in result.stderr, result
        assert not rejected.exists()


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve(strict=True))
    print("Bootstrap seed accepts valid source and withholds IR for rejected source.")
