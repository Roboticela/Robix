"""Record, retain and activate independently verified bootstrap generations."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

from Formats import FormatError
from Project import atomic_copy, atomic_json, build_guard, file_hash, inside
from Repository import managed_paths
from Tools.CheckArtifacts import verify


def source_revision(root):
    revision = subprocess.check_output(["git", "-C", root, "rev-parse", "HEAD"], text=True).strip()
    tree = hashlib.sha256()
    for path in managed_paths(root):
        if path.parts[0] in {"Bootstrap", "Native", "Source", "Packages"} and (root / path).is_file():
            if path.suffix in {".c", ".cpp", ".h", ".py", ".json", ".rx", ".rxp"}:
                tree.update(f"{path.as_posix()}\0{file_hash(root / path)}\n".encode())
    return {"Commit": revision, "InputsSha256": tree.hexdigest()}


def generation_id(manifest):
    return hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest()


def activate(directory, source, manifest):
    # The manifest is published last so readers can reject any interrupted projection.
    for name, checksum in manifest["sha256"].items():
        target = inside(directory, Path(name), "bootstrap artifact")
        if not target.is_file() or file_hash(target) != checksum:
            atomic_copy(source / name, target)
    atomic_copy(source / "Hashes.json", directory / "Hashes.json")
    atomic_json(directory / "ActiveGeneration.json", {"Generation": generation_id(manifest)})


def build(root, directory, assemble):
    generations = inside(directory, Path("Generations"), "bootstrap generation directory")
    generations.mkdir(parents=True, exist_ok=True)
    with build_guard(directory), tempfile.TemporaryDirectory(dir=generations) as temp:
        candidate = Path(temp) / "Candidate"
        candidate.mkdir()
        revision = source_revision(root)
        manifest = assemble(candidate, revision)
        if source_revision(root) != revision:
            raise FormatError("bootstrap sources changed during the build")
        verify(candidate)
        saved = generations / generation_id(manifest)
        if saved.exists():
            verify(saved)
            if json.loads((saved / "Hashes.json").read_text(encoding="utf-8")) != manifest:
                raise FormatError("bootstrap generation manifest mismatch")
        else:
            candidate.rename(saved)
        activate(directory, saved, manifest)
        return manifest


def rollback(directory, identifier):
    if not re.fullmatch(r"[0-9a-f]{64}", identifier):
        raise FormatError("expected a bootstrap generation SHA-256")
    source = directory / "Generations" / identifier
    if not (source / "Hashes.json").is_file() or source.resolve() != source:
        raise FormatError(f"unknown bootstrap generation {identifier}")
    with build_guard(directory):
        verify(source)
        manifest = json.loads((source / "Hashes.json").read_text(encoding="utf-8"))
        if generation_id(manifest) != identifier:
            raise FormatError("bootstrap generation manifest mismatch")
        activate(directory, source, manifest)
        return {"Generation": identifier, "Target": manifest["target"], "Verified": True}
