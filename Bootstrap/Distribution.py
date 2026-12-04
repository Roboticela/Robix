"""Inspect and verify a relocatable Robix installation."""
import json
import os
from pathlib import Path
import struct
import re
import subprocess
import tempfile

from Formats import FormatError
import Layout
import Packages
import Release
from Project import file_hash
import Targets
import TargetSupport


DIRECTORIES = Layout.INSTALL_DIRECTORIES


def version_info(target, llvm, channel=None):
    return {**Release.metadata(channel), "Target": target.name, "TargetTriple": target.triple,
            "PlatformAbi": target.abi, "LLVMVersion": llvm,
            "SupportedTargets": {name: value.status for name, value in Targets.TARGETS.items()},
            "ExternalTools": list(Layout.LLVM_TOOLS)}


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


def native_executable(path, target, role=None):
    """Inspect an executable without loading or running it."""
    data = path.read_bytes()
    try:
        if target.system == "Windows":
            header, = struct.unpack_from("<I", data, 0x3C)
            machine, _, _, _, _, optional, flags = struct.unpack_from("<HHIIIHH", data, header + 4)
            magic, = struct.unpack_from("<H", data, header + 24)
            entry, = struct.unpack_from("<I", data, header + 40)
            expected = {"X64": 0x8664, "ARM64": 0xAA64}[target.architecture]
            valid = (data.startswith(b"MZ") and header >= 64 and data[header:header + 4] == b"PE\0\0" and
                     machine == expected and optional >= 64 and magic == 0x20B and flags & 2 and not flags & 0x2000 and entry)
        else:
            kind, machine = struct.unpack_from("<HH", data, 16)
            entry, = struct.unpack_from("<Q", data, 24)
            expected = {"X64": 62, "ARM64": 183}[target.architecture]
            valid = data.startswith(b"\x7fELF\x02\x01\x01") and kind in {2, 3} and machine == expected and entry
    except struct.error:
        valid = False
    identity = ("RobixNativeTool=" + role + "\0").encode("ascii") if role else None
    if not valid or (identity is not None and identity not in data):
        raise FormatError(f"{path.name}: expected a native {target.name} {role or 'helper'} executable")


def dependency_inventory(root, target):
    paths = [*(root / "Bin" / Layout.release_binary(name, target) for name in Layout.BINARIES),
             *(root / "Library" / target.name / Layout.release_binary(name, target) for name in Layout.HELPERS)]
    windows = target.system == "Windows"
    reports = {}
    for path in paths:
        inspection = subprocess.check_output(["llvm-readobj", "--coff-imports" if windows else "--needed-libs", path],
                                             text=True, encoding="utf-8")
        if windows:
            imports = re.findall(r"(?mi)^\s*Name:\s*(\S+\.dll)\s*$", inspection)
            allowed = r"(?:kernel32|kernelbase|ntdll|advapi32|user32|shell32|ole32|bcrypt|ws2_32|dbghelp|version|psapi|imagehlp|ucrtbase|msvcrt|vcruntime140(?:_1)?|msvcp140(?:_[a-z0-9]+)?|api-ms-win-[a-z0-9-]+|llvm-c)\.dll"
        else:
            match = re.search(r"NeededLibraries \[(.*?)\]", inspection, re.S)
            imports = match[1].split() if match else []
            allowed = r"(?:lib(?:c|m|dl|pthread|rt|gcc_s|stdc\+\+|c\+\+|c\+\+abi|unwind|LLVM(?:-[0-9.]+)?)|ld-linux[-\w]*)\.so(?:\.[\w.]+)?"
        if any(not re.fullmatch(allowed, name, re.I) for name in imports):
            raise FormatError(f"{path.name}: unsupported native runtime dependency (the toolchain uses a native host)")
        reports[path.relative_to(root).as_posix()] = sorted(set(imports))
    return reports


def smoke(root, target, manifest):
    with tempfile.TemporaryDirectory(prefix="RobixRelease-") as temp:
        work = Path(temp)
        source = work / "Smoke.rx"
        source.write_text("Import Robix.Core; Function Main(): ExitCode { Return ExitCode.Success; }", encoding="ascii")
        for role in Layout.BINARIES:
            driver = root / "Bin" / Layout.release_binary(role, target)
            try:
                version = json.loads(subprocess.check_output([driver, "--Version", "--Json"], cwd=work, timeout=30))
                if (version["Tool"] != role or version["Version"] != manifest["ToolchainRelease"] or
                        any(version.get(key) != manifest.get(key) for key in ("Target", "LLVMVersion", "LanguageEdition",
                            "RuntimeAbi", "BootstrapAbi", "ManifestSchema", "ReleaseChannel"))):
                    raise FormatError(f"{role}: executable and release metadata disagree")
                if role == "Robix":
                    subprocess.run([driver, source], cwd=work, check=True, timeout=30, capture_output=True)
                else:
                    output = work / Layout.release_binary("Smoke", target)
                    subprocess.run([driver, source, output], cwd=work, check=True, timeout=30, capture_output=True)
                    subprocess.run([output], cwd=work, check=True, timeout=30, capture_output=True)
            except (OSError, subprocess.SubprocessError) as error:
                raise FormatError(f"{role}: installed runtime smoke check failed: {error}") from error


def verify(root, *, compatible_release=False):
    root = root.resolve()
    if not root.is_dir() or {path.name for path in root.iterdir()} != DIRECTORIES or not all(
            (root / directory).is_dir() for directory in DIRECTORIES):
        raise FormatError("expected the five Robix installation directories")
    if {path.name for path in (root / "Packages").iterdir()} != Layout.PACKAGE_DIRECTORIES or not all(
            (root / "Packages" / name).is_dir() for name in Layout.PACKAGE_DIRECTORIES):
        raise FormatError("distribution requires Packages/Builtin and Packages/Installed")
    actual = immutable_files(root)
    managed = {f"Shared/Toolchain/{name}" for name in Layout.MANAGED_MODULES} | {
        f"Shared/Toolchain/Benchmarks/{name}" for name in Layout.BENCHMARK_ASSETS}
    if {path for path in actual if path.startswith("Shared/Toolchain/")} != managed:
        raise FormatError("distribution toolchain files must match the installed module inventory")
    if any("Bootstrap" in Path(path).parts or "Source" in Path(path).parts or
           Path(path).suffix.lower() in {".cpp", ".h", ".hpp"} for path in actual):
        raise FormatError("distribution contains development-only sources")
    manifest = json.loads((root / Layout.MANIFEST).read_text(encoding="utf-8"))
    target = Targets.TARGETS.get(manifest.get("Target")) if isinstance(manifest, dict) else None
    if not target or target.status != "Initial" or not isinstance(manifest.get("LLVMVersion"), str):
        raise FormatError("invalid distribution target or version metadata")
    channel = manifest.get("ReleaseChannel")
    descriptor = Release.read(root / "Shared/Toolchain/Release.rxp")
    expected_descriptor = Release.metadata(channel)
    if compatible_release:
        expected_descriptor["ToolchainRelease"] = descriptor["ToolchainRelease"]
    expected_version = version_info(target, manifest["LLVMVersion"], channel)
    expected_version.update(expected_descriptor)
    if any(manifest.get(key) != value for key, value in expected_version.items()):
        raise FormatError("incompatible distribution version metadata")
    if descriptor != expected_descriptor:
        raise FormatError("incompatible installed release descriptor")
    if not (root / Layout.STARTUP).is_file() or (root / Layout.STARTUP).read_bytes() != Layout.startup_info(
            target, manifest["LLVMVersion"], channel, release=expected_descriptor["ToolchainRelease"]).encode("utf-8"):
        raise FormatError("incomplete or incompatible Robix startup identity")
    windows = target.system == "Windows"
    suffix = ".exe" if windows else ""
    library = Layout.library_inventory(target)
    bin_files = {Layout.release_binary(name, target) for name in Layout.BINARIES}
    optional = {Layout.release_binary(name, target) for name in Layout.OPTIONAL_BINARIES}
    required = {*(f"Bin/{name}" for name in bin_files),
                *(path.as_posix() for path in library.values()),
                *(f"Shared/{target.name}/{name}" for name in Layout.RUNTIME_IR), "Packages/Builtin/Catalog.json"}
    deployed = {file.name for file in (root / "Bin").iterdir()}
    if not bin_files <= deployed <= bin_files | optional or required - actual.keys():
        raise FormatError("distribution is missing required tools or runtime files")
    for name in sorted(deployed):
        native_executable(root / "Bin" / name, target, Path(name).stem)
    for name in Layout.HELPERS:
        native_executable(root / "Library" / target.name / Layout.release_binary(name, target), target)
    if not windows and os.name != "nt" and any(not os.access(root / path, os.X_OK) for path in
            [*(f"Bin/{name}" for name in bin_files), *(f"Library/{target.name}/{name}" for name in Layout.HELPERS)]):
        raise FormatError("distribution tools require executable permissions")
    if manifest.get("Sha256") != actual:
        expected = manifest.get("Sha256")
        changed = sorted({*expected, *actual} - {key for key in actual if actual[key] == expected.get(key)}) if isinstance(expected, dict) else []
        raise FormatError("distribution integrity mismatch" + (": " + ", ".join(changed[:8]) if changed else ""))
    documents = manifest.get("DocumentationFiles", [])
    actual_docs = list((root / "Documentation").iterdir())
    if documents not in ([], list(Layout.RELEASE_DOCUMENTS)) or (
            {path.name for path in actual_docs} != set(documents) or any(not path.is_file() for path in actual_docs)):
        raise FormatError("invalid release documentation inventory; initial releases require an empty Documentation directory")
    if manifest.get("NativeDependencies") != dependency_inventory(root, target):
        raise FormatError("incorrect release native dependency inventory")
    TargetSupport.verify(root, manifest, target, actual)
    packages = Packages.catalog(root / "Packages/Builtin", development=False)
    if manifest.get("BuiltinPackages") != {row["Name"]: row["Version"] for row in packages if "Version" in row}:
        raise FormatError("distribution built-in package versions do not match the release metadata")
    return manifest
