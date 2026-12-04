"""Materialize non-production source fixtures and compare diagnostic codes."""
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Formats import project_sources
import Layout


def verify(build, work):
    work.mkdir()
    fixtures = ROOT / "Tests/Fixtures/Invalid"
    cases = {"TypeMismatch": "Type001", "ManualAllocationLeak": "Ownership003"}
    for name, code in cases.items():
        fixture = fixtures / f"{name}.rx.txt"
        (work / fixture.name).write_bytes(fixture.read_bytes())
        assert not project_sources(work, {"SourceDirectory": ["."]})
        source = work / f"{name}.rx"
        source.write_bytes(fixture.read_bytes())
        for tool in ("Robixc", "Robix"):
            result = subprocess.run([Layout.tool(build, tool), source, "--Verify", "--Json"],
                                    capture_output=True, text=True, timeout=45)
            assert result.returncode == 1, result
            assert code in {entry["Code"] for entry in map(json.loads, result.stderr.splitlines())}, result
        source.unlink()


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
