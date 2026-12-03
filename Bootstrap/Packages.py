"""Validate locally published packages and read the standard package catalog."""
import json
import os
from pathlib import Path
import re
import tempfile

from Formats import FormatError, load

PACKAGE_NAME = r"[A-Za-z][A-Za-z_0-9]*(?:\.[A-Za-z][A-Za-z_0-9]*)+"
PART = r"(?:0|[1-9][0-9]{0,9})"
VERSION = rf"{PART}\.{PART}\.{PART}"
HEADER = re.compile(rf'\s*Package\s+({PACKAGE_NAME})\s+Version\s+"({VERSION})"\s+Edition\s+"1"\s*;')
SOURCE_LIMIT = 1024 * 1024


def catalog(root):
    entries = json.loads((root / "Catalog.json").read_text(encoding="utf-8"))
    for entry in entries:
        package = root.joinpath(*entry["Name"].split(".")).with_suffix(".rx")
        if entry["Status"] == "Available":
            if not package.is_file():
                raise FormatError(f"standard package source is missing for {entry['Name']}")
            manifest = load(package.with_suffix(".rxp"))
            for key in ("Documentation", "Test", "MemoryCheck", "Benchmark"):
                if not manifest.get(key):
                    raise FormatError(f"{entry['Name']} must declare {key} in its manifest")
            entry["Version"] = manifest["Version"]
    return entries


def publish(manifest, repository, verify):
    config = load(manifest)
    if config["Kind"] != "Package" or "Entry" not in config or "Version" not in config:
        raise FormatError("publish requires a Package manifest with Entry and Version")
    source = (manifest.resolve().parent / config["Entry"]).resolve()
    if not source.is_relative_to(manifest.resolve().parent):
        raise FormatError("the package entry must stay inside the manifest directory")
    with source.open("rb") as input_file:
        payload = input_file.read(SOURCE_LIMIT + 1)
    if len(payload) > SOURCE_LIMIT:
        raise FormatError("published package source exceeds one MiB")
    try:
        header = HEADER.match(payload.decode("ascii"))
    except UnicodeDecodeError as error:
        raise FormatError("published package source must use ASCII bootstrap syntax") from error
    if not header:
        raise FormatError('expected Package Vendor.Name Version "1.2.3" Edition "1";')
    name, version = header.groups()
    if version != config["Version"] or any(int(part) > 0xFFFFFFFF for part in version.split(".")):
        raise FormatError("manifest and source require the same canonical package version")
    segments = name.split(".")
    if segments[0].casefold() == "robix" or segments[-1] != config["Name"]:
        raise FormatError("the package name must match the manifest and use an author namespace")

    repository.mkdir(parents=True, exist_ok=True)
    root = repository.resolve()
    parent = root
    for segment in segments[:-1]:
        parent /= segment
        parent.mkdir(exist_ok=True)
        if not parent.is_dir() or parent.resolve() != parent:
            raise FormatError("package repositories may not contain linked namespaces")
    destination = parent / (segments[-1] + ".rx")
    if destination.exists() or destination.is_symlink():
        raise FormatError(f"{name} is already published in this repository")
    with tempfile.TemporaryDirectory(dir=parent) as temporary:
        staged = Path(temporary) / destination.name
        staged.write_bytes(payload)
        verify(staged, root)
        try:
            os.link(staged, destination)
        except FileExistsError as error:
            raise FormatError(f"{name} is already published in this repository") from error
    return {"Name": name, "Version": version, "Source": str(destination)}
