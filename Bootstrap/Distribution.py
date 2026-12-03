"""Stage and verify a relocatable Robix installation."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from Formats import FormatError
import Layout
import Packages
from Project import file_hash
import Targets


DIRECTORIES = {"Bin", "Packages", "Shared", "Library", "Documentation"}


def version_info(target, llvm):
    return {"LayoutVersion": 1, "LanguageEdition": Layout.EDITION, "RuntimeAbi": Layout.RUNTIME_ABI,
            "PackageVersionScheme": "SemVerRelease", "Target": target.name, "TargetTriple": target.triple,
            "PlatformAbi": target.abi, "LLVMVersion": llvm,
            "ExternalTools": ["clang", "opt", "llvm-link", "lli", "llc", "llvm-ar", "llvm-objcopy"]}


def immutable_files(root):
    files = {}
    for directory, folders, names in os.walk(root):
        parent = Path(directory)
        for name in (*folders, *names):
            path = parent / name
            if path.resolve() != path or path.is_symlink():
                raise FormatError(f"distribution contains a linked path: {path.relative_to(root)}")
        if parent == root / "Packages" and "Installed" in folders:
            folders.remove("Installed")
        for name in names:
            path = parent / name
            relative = path.relative_to(root).as_posix()
            if relative != Layout.MANIFEST:
                if not path.is_file():
                    raise FormatError(f"distribution contains a non-file entry: {relative}")
                files[relative] = file_hash(path)
    return dict(sorted(files.items()))


def verify(root):
    root = root.resolve()
    if not root.is_dir() or {path.name for path in root.iterdir()} != DIRECTORIES or not all(
            (root / directory).is_dir() for directory in DIRECTORIES):
        raise FormatError("expected the five Robix installation directories")
    if not all((root / "Packages" / name).is_dir() for name in ("Builtin", "Installed")):
        raise FormatError("distribution requires Packages/Builtin and Packages/Installed")
    actual = immutable_files(root)
    manifest = json.loads((root / Layout.MANIFEST).read_text(encoding="utf-8"))
    target = Targets.TARGETS.get(manifest.get("Target")) if isinstance(manifest, dict) else None
    if not target or target.status != "Initial" or not isinstance(manifest.get("LLVMVersion"), str):
        raise FormatError("invalid distribution target or version metadata")
    if any(manifest.get(key) != value for key, value in version_info(target, manifest["LLVMVersion"]).items()):
        raise FormatError("incompatible distribution version metadata")
    windows = target.system == "Windows"
    suffix = ".exe" if windows else ""
    library = f"RobixRuntime-{target.name}" + (".lib" if windows else ".a")
    bin_files = {name + suffix for name in Layout.BINARIES}
    required = {*(f"Bin/{name}" for name in bin_files),
                *(f"Library/{target.name}/{name}{suffix}" for name in Layout.HELPERS),
                f"Library/{target.name}/{library}",
                *(f"Shared/{target.name}/{name}" for name in Layout.RUNTIME_IR), "Packages/Builtin/Catalog.json"}
    if {file.name for file in (root / "Bin").iterdir()} != bin_files or required - actual.keys():
        raise FormatError("distribution is missing required tools or runtime files")
    if not windows and os.name != "nt" and any(not os.access(root / path, os.X_OK) for path in
            [*(f"Bin/{name}" for name in bin_files), *(f"Library/{target.name}/{name}" for name in Layout.HELPERS)]):
        raise FormatError("distribution tools require executable permissions")
    if manifest.get("Sha256") != actual:
        expected = manifest.get("Sha256")
        changed = sorted({*expected, *actual} - {key for key in actual if actual[key] == expected.get(key)}) if isinstance(expected, dict) else []
        raise FormatError("distribution integrity mismatch" + (": " + ", ".join(changed[:8]) if changed else ""))
    Packages.catalog(root / "Packages/Builtin")
    return manifest


def stage(output, bootstrap, builtin, scripts, target, llvm):
    output = output.absolute()
    if output.exists() or output.is_symlink():
        raise FormatError(f"distribution destination already exists: {output}")
    if Layout.installed(bootstrap):
        raise FormatError("stage a distribution from a bootstrap build")
    hashes = json.loads((bootstrap / "Hashes.json").read_text(encoding="utf-8"))
    if (not isinstance(hashes, dict) or not isinstance(hashes.get("sha256"), dict) or hashes.get("llvm") != llvm or
            not isinstance(hashes.get("target"), str) or not Targets.same(hashes["target"], target.triple)):
        raise FormatError("bootstrap artifacts do not match the selected host toolchain")

    def verified_file(relative):
        path = bootstrap / relative
        if not path.is_file() or hashes["sha256"].get(relative) != file_hash(path):
            raise FormatError(f"bootstrap artifact failed integrity verification: {relative}")
        return path

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        staged = Path(temp) / "Robix"
        for directory in (*DIRECTORIES, "Packages/Builtin", "Packages/Installed", "Shared/Toolchain", "Shared/LLVM",
                          *(f"Shared/{name}" for name in Targets.TARGETS), f"Library/{target.name}"):
            (staged / directory).mkdir(parents=True, exist_ok=True)
        for name in Layout.BINARIES + Layout.HELPERS:
            binary = Layout.binary_name(name)
            directory = staged / "Bin" if name in Layout.BINARIES else staged / "Library" / target.name
            shutil.copy2(verified_file(binary), directory / binary)
        for name in Layout.RUNTIME_IR:
            shutil.copyfile(verified_file(name), staged / "Shared" / target.name / name)
        library = staged / "Library" / target.name / Layout.library_name(target.name)
        subprocess.run(["llvm-ar", "rcsD", library, verified_file("Host.o")], check=True)
        packages = Packages.catalog(builtin)
        for package in packages:
            if package["Status"] == "Available":
                relative = Path(*package["Name"].split(".")).with_suffix(".rx")
                if file_hash(verified_file((Path("Packages") / relative).as_posix())) != file_hash(builtin / relative):
                    raise FormatError(f"bootstrap standard package is stale: {package['Name']}")
        for path in sorted(builtin.iterdir()):
            destination = staged / "Packages/Builtin" / path.name
            if path.is_dir():
                shutil.copytree(path, destination, symlinks=True, ignore=shutil.ignore_patterns("Build", "__pycache__"))
            elif path.name == "Catalog.json":
                shutil.copyfile(path, destination)
        for script in sorted(scripts.glob("*.py")):
            shutil.copyfile(script, staged / "Shared/Toolchain" / script.name)
        manifest = {**version_info(target, llvm), "Sha256": immutable_files(staged)}
        (staged / Layout.MANIFEST).write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        verify(staged)
        if output.exists() or output.is_symlink():
            raise FormatError(f"distribution destination already exists: {output}")
        staged.rename(output)
    return manifest
