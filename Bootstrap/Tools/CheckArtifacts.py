"""Validate the outputs and fixed point of a completed bootstrap build."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import sys


def verify(build):
    root = build.resolve()
    manifest = json.loads((root / "Hashes.json").read_text(encoding="utf-8"))
    artifacts = manifest["sha256"]
    if not isinstance(artifacts, dict) or not artifacts:
        raise ValueError("expected bootstrap artifact hashes")
    if "release" in manifest:
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        import Release
        version = manifest["release"]
        if not isinstance(version, dict) or version != Release.metadata(version.get("ReleaseChannel")):
            raise ValueError("incompatible bootstrap release metadata")
    for name, expected in artifacts.items():
        relative = PurePosixPath(name)
        if not relative.parts or relative.is_absolute() or ".." in relative.parts or "\\" in name or ":" in name:
            raise ValueError(f"invalid bootstrap artifact path {name}")
        artifact = root / relative
        if not artifact.resolve().is_relative_to(root) or not artifact.is_file():
            raise ValueError(f"missing bootstrap artifact {name}")
        with artifact.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        if digest != expected:
            raise ValueError(f"bootstrap artifact changed: {name}")
    for stage, converged in (("Stage2.c", "SelfHost.c"), ("Stage2", "SelfHost")):
        suffix = ".exe" if stage + ".exe" in artifacts else ""
        if stage + suffix not in artifacts or artifacts[stage + suffix] != artifacts.get(converged + suffix):
            raise ValueError(f"bootstrap output did not reach a fixed point: {stage}")
    if "stages" in manifest:
        recorded = manifest["stages"]
        expected = {
            "Stage0": {f"Seed{suffix}": f"Seed{suffix}"},
            "Stage1": {f"Compiler{suffix}": f"Stage1{suffix}", "Compiler.rx": "Compiler.rx"},
            "Stage2": {f"Compiler{suffix}": f"Stage2{suffix}", "Compiler.c": "Stage2.c"},
            "Stage3": {f"Compiler{suffix}": f"SelfHost{suffix}", "Compiler.c": "SelfHost.c"},
        }
        if set(recorded) != expected.keys():
            raise ValueError("incomplete bootstrap stage provenance")
        for index, (stage, aliases) in enumerate(expected.items()):
            row = recorded[stage]
            hashes = row["Sha256"]
            if (row["Target"] != manifest["target"] or row["Source"] != manifest["source"] or
                    not row["Optimization"] or
                    row["ProducedBy"] != (f"Stage{index - 1}" if index else manifest["stage0Compiler"]) or
                    hashes.keys() != aliases.keys() or any(
                        value != artifacts[f"Stages/{stage}/{name}"] or value != artifacts[aliases[name]]
                        for name, value in hashes.items())):
                raise ValueError(f"bootstrap provenance mismatch: {stage}")
        report = json.loads((root / "Reports/BootstrapEquivalence.json").read_text(encoding="utf-8"))
        if ("Reports/BootstrapEquivalence.json" not in artifacts or
                report != {"Stage2": recorded["Stage2"]["Sha256"], "Stage3": recorded["Stage3"]["Sha256"],
                           "Equivalent": True} or report["Stage2"] != report["Stage3"]):
            raise ValueError("invalid bootstrap equivalence report")
    return {"Artifacts": len(artifacts), "FixedPoint": True}


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise ValueError("usage: CheckArtifacts.py BuildDirectory")
        print(json.dumps(verify(Path(sys.argv[1])), indent=2))
    except (OSError, ValueError, KeyError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(1)
