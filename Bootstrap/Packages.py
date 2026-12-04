"""Validate locally published packages and read the standard package catalog."""
import json
import os
from pathlib import Path
import re
import tempfile

from Formats import FormatError, load
import SourceTrivia

PACKAGE_NAME = r"[A-Za-z][A-Za-z_0-9]*(?:\.[A-Za-z][A-Za-z_0-9]*)+"
PART = r"(?:0|[1-9][0-9]{0,9})"
VERSION = rf"{PART}\.{PART}\.{PART}"
HEADER = re.compile(rf'\s*Package\s+({PACKAGE_NAME})\s+Version\s+"({VERSION})"\s+Edition\s+"1"\s*;')
SEGMENT = r"[A-Za-z][A-Za-z_0-9]*"
TOKEN_HEADER = re.compile(rf'Package ({SEGMENT}(?: \. {SEGMENT})+) Version "({VERSION})" Edition "1" ;')
SOURCE_LIMIT = 1024 * 1024


def source_payload(seed, source):
    """Assemble verified sibling source files into the single-source publication format."""
    def scan(path):
        data, tokens = SourceTrivia.read(seed, path)
        if len(data) > SOURCE_LIMIT:
            raise FormatError(f"{path}: package source exceeds one MiB")
        tokens = [token for token in tokens if token["Kind"] not in {"Whitespace", "LineComment", "BlockComment"}]
        spellings = [data[token["ByteStart"]:token["ByteEnd"]] for token in tokens]
        body = next((index + 1 for index, word in enumerate(spellings) if word == b";"), len(tokens) - 1)
        header_text = b" ".join(spellings[:body]).decode("utf-8")
        header = TOKEN_HEADER.fullmatch(header_text)
        if not header:
            raise FormatError(f'{path}: expected Package Vendor.Name Version "1.2.3" Edition "1";')
        name, version = header.groups()
        return data, tokens, spellings, body, (name.replace(" ", ""), version)

    data, tokens, words, index, identity = scan(source)
    if words[index].lower() == b"languageprofile":
        if index + 2 >= len(words) or words[index + 2] != b";":
            raise FormatError(f"{source}: expected LanguageProfile followed by a profile name and ';'")
        index += 3
    while words[index] == b"Import":
        index += 1
        while words[index] not in (b";", b""):
            index += 1
        if not words[index]:
            raise FormatError(f"{source}: unterminated import")
        index += 1

    fragments = []
    files = {source.name: data}
    previous = 0
    chunks = []
    while words[index] == b"Source":
        if index + 2 >= len(tokens) or words[index + 2] != b";" or not re.fullmatch(
                rb'"[A-Za-z][A-Za-z_0-9]*\.rx"', words[index + 1]):
            raise FormatError(f"{source}: expected Source followed by a quoted sibling .rx filename and ';'")
        name = words[index + 1][1:-1].decode("ascii")
        if name in files or len(files) >= 32:
            raise FormatError(f"{source}: expected a unique source within the 32-file package limit")
        path = next((item for item in source.parent.iterdir() if item.name == name), None)
        if path is None or not path.is_file() or path.is_symlink():
            raise FormatError(f"{source}: cannot open package source {name} with that exact spelling")
        contents, spans, spellings, body, declared = scan(path)
        if declared != identity:
            raise FormatError(f"{path}: package identity and version must match {source}")
        if spellings[body].lower() in (b"import", b"source", b"languageprofile"):
            raise FormatError(f"{path}: language profiles, imports and source directives belong in the entry")
        files[name] = contents
        chunks.append(data[previous:tokens[index]["ByteStart"]])
        fragments.append(contents[spans[body - 1]["ByteEnd"]:])
        index += 3
        previous = tokens[index - 1]["ByteEnd"]
    if not fragments:
        return data, identity, {}
    payload = b"\n".join((*chunks, *fragments, data[previous:]))
    if len(payload) > SOURCE_LIMIT:
        raise FormatError(f"{source}: assembled package source exceeds one MiB")
    return payload, identity, files


def stage_sources(directory, files):
    directory.mkdir()
    for name, contents in files.items():
        (directory / name).write_bytes(contents)
    return directory / next(iter(files))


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


def publish(manifest, repository, verify, seed):
    config = load(manifest)
    if config["Kind"] != "Package" or "Entry" not in config or "Version" not in config:
        raise FormatError("publish requires a Package manifest with Entry and Version")
    source = (manifest.resolve().parent / config["Entry"]).resolve()
    if not source.is_relative_to(manifest.resolve().parent):
        raise FormatError("the package entry must stay inside the manifest directory")
    payload, (name, version), originals = source_payload(seed, source)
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
        if originals:
            verify(stage_sources(Path(temporary) / "Sources", originals), root)
        staged = Path(temporary) / destination.name
        staged.write_bytes(payload)
        verify(staged, root)
        try:
            os.link(staged, destination)
        except FileExistsError as error:
            raise FormatError(f"{name} is already published in this repository") from error
    return {"Name": name, "Version": version, "Source": str(destination)}
