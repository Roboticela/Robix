"""Exercise stage provenance, archive integrity, and rollback."""
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Bootstrap"))
import Generations
from Tools.CheckArtifacts import verify as check_artifacts


def verify(build, work):
    build = build.resolve()
    original = json.loads((build / "ActiveGeneration.json").read_text())["Generation"]
    archive = build / "Generations" / original
    saved = work / "Generations" / original
    shutil.copytree(archive, saved)
    assert check_artifacts(saved)["FixedPoint"]
    manifest = json.loads((saved / "Hashes.json").read_text())
    assert sorted(manifest["stages"]) == ["Stage0", "Stage1", "Stage2", "Stage3"]
    assert [manifest["stages"][f"Stage{index}"]["ProducedBy"] for index in range(1, 4)] == [
        "Stage0", "Stage1", "Stage2",
    ]
    assert (Generations.rollback(work, original))["Verified"]
    assert check_artifacts(work)["FixedPoint"]
    unit = "Stages/Stage1/Compiler.rx"
    (work / unit).write_bytes(b"damaged active copy")
    assert Generations.rollback(work, original)["Generation"] == original
    assert check_artifacts(work)["FixedPoint"]

    (saved / unit).write_bytes(b"damaged retained generation")
    try:
        Generations.rollback(work, original)
    except ValueError as error:
        assert "artifact changed" in str(error)
    else:
        raise AssertionError("rollback accepted a damaged generation")
    assert check_artifacts(work)["FixedPoint"]


if __name__ == "__main__":
    verify(*(Path(value).resolve() for value in sys.argv[1:]))
    print("Bootstrap stage provenance, integrity and rollback passed")
