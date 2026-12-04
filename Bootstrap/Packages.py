"""Validate locally published packages and read the standard package catalog."""
import json
import os
from pathlib import Path
import re
import tempfile

from Formats import FormatError, Parser, checked_names, load, native_artifacts
import BuiltinCatalog
import Encoding
import Layout
import Release
import SourceTrivia
import Targets

PACKAGE_NAME = r"[A-Za-z][A-Za-z_0-9]*(?:\.[A-Za-z][A-Za-z_0-9]*)+"
PART = r"(?:0|[1-9][0-9]{0,9})"
VERSION = rf"{PART}\.{PART}\.{PART}"
HEADER = re.compile(rf'\s*Package\s+({PACKAGE_NAME})\s+Version\s+"({VERSION})"\s+Edition\s+"1"\s*;')
SEGMENT = r"[A-Za-z][A-Za-z_0-9]*"
TOKEN_HEADER = re.compile(rf'Package ({SEGMENT}(?: \. {SEGMENT})+) Version "({VERSION})" Edition "1" ;')
SOURCE_LIMIT = 1024 * 1024
OFFICIAL_NAME = r"Robix(?:\.[A-Z][A-Za-z0-9]*)+"
PASCAL_PATH = r"[A-Z][A-Za-z0-9]*(?:\.[A-Z][A-Za-z0-9]*)*"


def reserved_namespace(name):
    return name.split(".", 1)[0].casefold() == "robix"


def builtin_manifest(directory):
    return directory / (directory.name + ".rxp")


def check_development_package(directory):
    manifest = builtin_manifest(directory)
    if (not directory.is_dir() or directory.is_symlink() or manifest.is_symlink() or
            not manifest.is_file() or {path.name for path in directory.iterdir()} != {manifest.name}):
        raise FormatError(f"{directory.name}: expected only the development manifest {manifest.name}")
    expected = {"Kind": "Package", "Name": directory.name.rsplit(".", 1)[-1],
                "FormatVersion": Release.METADATA["ManifestSchema"]}
    if load(manifest) != expected:
        raise FormatError(f"{manifest}: development manifests declare only package identity and format")


def source_payload(seed, source, *, imports=None):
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
        start = index
        while words[index] not in (b";", b""):
            index += 1
        if not words[index]:
            raise FormatError(f"{source}: unterminated import")
        if imports is not None:
            directive = b" ".join(words[start:index])
            qualified = re.match(rb"(?:Syntax )?([A-Za-z][A-Za-z0-9_]*(?: \. [A-Za-z][A-Za-z0-9_]*)+)", directive)
            if not qualified:
                raise FormatError(f"{source}: built-in package imports require a qualified name")
            imports.add(qualified[1].replace(b" ", b"").decode("ascii"))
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


def official_layout(root, name):
    if not re.fullmatch(OFFICIAL_NAME, name):
        raise FormatError(f"invalid official package name {name}")
    directory = root / name
    leaf = name.rsplit(".", 1)[-1]
    manifest = builtin_manifest(directory)
    if not manifest.exists() and not manifest.is_symlink():
        manifest = directory / (leaf + ".rxp")
    if not directory.is_dir() or directory.is_symlink() or not manifest.is_file() or manifest.is_symlink():
        raise FormatError(f"official package {name} is unavailable")
    members = {path.name: path for path in directory.iterdir()}
    checked_names(directory, members)
    if any(not path.is_file() or path.is_symlink() or path.resolve() != path for path in members.values()):
        raise FormatError(f"{name}: built-in package directories must be flat and contain regular files")
    config = load(manifest)
    version = config.get("Version", "")
    if (config["Kind"] != "Package" or config["Name"] != leaf or config.get("Entry") != leaf + ".rx" or
            not re.fullmatch(VERSION, version) or any(int(part) > 0xFFFFFFFF for part in version.split("."))):
        raise FormatError(f"{name}: invalid official package identity, entry or version")
    for key in ("Documentation", "Test", "MemoryCheck", "Benchmark"):
        if not config.get(key):
            raise FormatError(f"{name}: declare {key} in the package manifest")
    files = {manifest.name, config["Entry"], config["Documentation"],
             *(artifact["File"] for artifact in native_artifacts(config))}
    for field in ("Test", "MemoryCheck", "Benchmark", "Source", "TestInput", "SyntaxExtension", "CompilerExtension",
                  "License", "Attribution"):
        files.update(config.get(field, ()))
    if not files <= members.keys():
        raise FormatError(f"{name}: manifest file references must name files in the package directory")
    for item in [config["Entry"], *config.get("Source", ())]:
        header = HEADER.match(Encoding.decode(members[item].read_bytes(), members[item]))
        if not header or header.groups() != (name, version):
            raise FormatError(f"{name}: package source identity mismatch in {item}")
    dependency_sets = [config.get("Dependency", {}), *(settings.get("Dependency", {}) for settings in config.get("Target", {}).values())]
    if any(not re.fullmatch(OFFICIAL_NAME, dependency) or settings.get("Source", "Official") != "Official" or
           any(override.get("Source", "Official") != "Official" for override in settings.get("Target", {}).values())
           for dependencies in dependency_sets for dependency, settings in dependencies.items()):
        raise FormatError(f"{name}: built-in dependencies must come from Official")
    if any(path.suffix.lower() == ".rxp" and path != manifest for path in members.values()):
        raise FormatError(f"{name}: use one .rxp manifest per independently distributed package")
    pattern = r"[A-Z][A-Za-z0-9]*"
    artifacts = set()
    for target in Targets.TARGETS.values():
        types = ["obj"] if target.object_format == "COFF" else ["o"]
        for library in target.library_formats:
            types.append(library.role + library.suffix if library.suffix == ".lib" else library.suffix[1:])
        native = rf"{re.escape(name)}(?:\.{pattern})?\.{target.name}\.(?:{'|'.join(map(re.escape, types))})"
        generated = rf"{pattern}\.{target.name}\.(?:ll|asm)"
        artifacts.update(filename for filename in members if re.fullmatch(rf"(?:{native}|{generated})", filename))
    binary = {artifact["File"] for artifact in native_artifacts(config)}
    for artifact in native_artifacts(config):
        filename = artifact["File"]
        module = filename[len(name) + 1:].split(".")[0]
        expected = Targets.package_artifact_name(name, artifact["TargetName"], artifact["Role"])
        if filename != expected and (artifact["Role"] != "Object" or
                filename != Targets.package_artifact_name(name, artifact["TargetName"], "Object", module)):
            raise FormatError(f"{name}: NativeArtifact {filename} must match its declared role and target")
    for filename, path in members.items():
        if path.suffix.lower() in {".a", ".asm", ".dll", ".lib", ".ll", ".o", ".obj", ".so"} and filename not in artifacts:
            raise FormatError(f"{name}: target-qualified native artifact name required for {filename}")
        if filename in artifacts and path.suffix.lower() not in {".ll", ".asm"} and filename not in binary:
            raise FormatError(f"{name}: {filename} requires a NativeArtifact declaration")
        if filename.endswith(".test.rx"):
            files.add(filename)
    return manifest, config, [members[filename] for filename in sorted(files | artifacts)]


def builtin_snapshot(root, seed=None, *, development=True):
    root = root.resolve()
    catalog_path = root / "Catalog.json"
    if catalog_path.is_symlink():
        raise FormatError("built-in package catalog must be a regular file")
    entries = json.loads(catalog_path.read_text(encoding="utf-8"))
    if not isinstance(entries, list) or not entries:
        raise FormatError("built-in catalog must list named package entries")
    seen = set()
    directories = set()
    files = [catalog_path]
    dependencies = {}
    source_imports = {}
    for entry in entries:
        name = entry.get("Name") if isinstance(entry, dict) else None
        if (not isinstance(name, str) or not re.fullmatch(OFFICIAL_NAME, name) or name.casefold() in seen or
                entry.get("Status") not in ("Available", "Reserved", "Deferred")):
            raise FormatError(f"invalid or duplicate built-in catalog entry {name}")
        seen.add(name.casefold())
        capabilities = entry.get("Capabilities", {})
        if (not isinstance(capabilities, dict) or any(
                not re.fullmatch(PASCAL_PATH, capability) or status not in ("Available", "Internal", "Reserved", "Deferred")
                or (status == "Available" and entry["Status"] != "Available")
                for capability, status in capabilities.items())):
            raise FormatError(f"{name}: invalid built-in capability status or namespace")
        if "Owner" in entry and not (isinstance(entry["Owner"], str) and entry["Owner"].strip() and capabilities):
            raise FormatError(f"{name}: package capabilities require an owner")
        if "Directory" in entry:
            if entry["Directory"] != "Development" or entry["Status"] != "Reserved" or not entry.get("Owner"):
                raise FormatError(f"{name}: only reserved packages may use a development manifest")
            if development:
                directories.add(name)
                check_development_package(root / name)
        if entry["Status"] == "Available":
            directories.add(name)
            manifest, config, selected = official_layout(root, name)
            if development and manifest != builtin_manifest(root / name):
                raise FormatError(f"{name}: the built-in manifest filename must be {name}.rxp")
            dependencies[name] = set(config.get("Dependency", ()))
            if seed is not None:
                source = manifest.parent / config["Entry"]
                source_imports[name] = set()
                _, _, modules = source_payload(seed, source, imports=source_imports[name])
                if modules.keys() - {source.name} != set(config.get("Source", ())):
                    raise FormatError(f"{name}: the manifest Source list must match the package source directives")
            entry["Version"] = config["Version"]
            entry["ToolchainRelease"] = Layout.RELEASE
            files.extend(selected)
    if {item.name for item in root.iterdir()} != directories | {"Catalog.json"}:
        raise FormatError("built-in package directories must match the catalog and its development manifests")
    graph = BuiltinCatalog.check_layers(entries, require_ownership=development)
    for name, imports in dependencies.items():
        if name in graph:
            BuiltinCatalog.check_imports(name, imports, graph)
            BuiltinCatalog.check_imports(name, source_imports.get(name, ()), graph, namespaces=True)
    return entries, [path.relative_to(root) for path in files]


def catalog(root, *, development=True):
    return builtin_snapshot(root, development=development)[0]


def release_manifest(path, targets):
    parser = Parser(path)
    config = parser.manifest()
    excluded = set()
    changes = []
    for name, artifact in config.get("NativeArtifact", {}).items():
        if artifact["TargetName"] not in targets:
            excluded.add(artifact["File"])
            changes.append(parser.locations[("NativeArtifact", name)])
    if not excluded:
        return parser.original, excluded
    source = parser.source
    for start, end in sorted(changes, reverse=True):
        source = source[:start] + source[end:]
    return source.encode("utf-8"), excluded


def publish(manifest, repository, verify, seed):
    Layout.allow_package_store(repository)
    config = load(manifest)
    if config["Kind"] != "Package" or "Entry" not in config or "Version" not in config:
        raise FormatError("publish requires a Package manifest with Entry and Version")
    if any(config.get(key) for key in ("NativeArtifact", "License", "Attribution")):
        raise FormatError("use --Versioned to publish package support files")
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
