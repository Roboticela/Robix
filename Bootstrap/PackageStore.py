"""Versioned package storage and exact dependency resolution."""
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import tempfile
from urllib.error import URLError
from urllib.parse import quote
from urllib.request import HTTPRedirectHandler, Request, build_opener

from Formats import FormatError, Parser, load, native_artifacts
from Packages import HEADER, PACKAGE_NAME, SOURCE_LIMIT, VERSION, official_layout, reserved_namespace
import Targets
import Trust
import Encoding

ASSET_LIMIT = 32 * 1024 * 1024
DEVICE_NAMES = re.compile(r"(?i)(?:con|prn|aux|nul|com[1-9]|lpt[1-9])\Z")


def package_directory(root, name):
    if not re.fullmatch(PACKAGE_NAME, name) or DEVICE_NAMES.fullmatch(name.split(".", 1)[0]):
        raise FormatError("expected a portable qualified package name")
    return root / name


def version_key(version):
    if not re.fullmatch(VERSION, version):
        raise FormatError(f"expected a canonical package version, found {version}")
    numbers = tuple(map(int, version.split(".")))
    if any(number > 0xFFFFFFFF for number in numbers):
        raise FormatError("package version field exceeds UInt32")
    return numbers


def compatible(version, requirement):
    actual = version_key(version)
    if not requirement.startswith("^"):
        return actual == version_key(requirement)
    pieces = requirement[1:].split(".")
    if not 1 <= len(pieces) <= 3:
        raise FormatError("caret requirements need one to three version components")
    minimum = version_key(".".join(pieces + ["0"] * (3 - len(pieces))))
    boundary = next((index for index, value in enumerate(minimum) if value), min(len(pieces) - 1, 2))
    return actual >= minimum and actual[:boundary + 1] == minimum[:boundary + 1]


def requirements(config, target):
    result = {}
    for name, dependency in config.get("Dependency", {}).items():
        if "." not in name and "Source" not in dependency:
            continue  # Legacy flat-package annotations remain compatible.
        if not re.fullmatch(PACKAGE_NAME, name):
            raise FormatError("versioned dependencies require a qualified package name")
        result[name] = {**dependency, **Targets.override(dependency.get("Target", {}), target)}
    return result


def package_location(root, name, version):
    version_key(version)
    return package_directory(root, name) / version


def contained(root, path):
    root = root.resolve()
    resolved = path.resolve()
    if not resolved.is_relative_to(root) or resolved != path.absolute() or path.is_symlink():
        raise FormatError("package path escapes its repository or uses a linked entry")
    return resolved


def bounded_file(path, limit):
    with path.open("rb") as stream:
        result = stream.read(limit + 1)
    if len(result) > limit:
        raise FormatError("package metadata or source exceeds its size limit")
    return result


@dataclass(frozen=True)
class Bundle:
    name: str
    version: str
    source: bytes
    manifest: bytes
    config: dict
    signature: bytes = b""
    modules: tuple = ()
    assets: tuple = ()

    @property
    def integrity(self):
        digest = hashlib.sha256()
        inputs = [self.manifest, self.source]
        for filename, content in (*self.modules, *self.assets):
            inputs.extend((filename.encode("utf-8"), content))
        for part in inputs:
            digest.update(len(part).to_bytes(8, "big"))
            digest.update(part)
        return "sha256:" + digest.hexdigest()


def support_names(config):
    names = [*(artifact["File"] for artifact in native_artifacts(config)),
             *config.get("License", ()), *config.get("Attribution", ())]
    seen = {"package.rx", "package.rxp", "package.sig"}
    for name in names:
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", name) or name.casefold() in seen:
            raise FormatError(f"invalid or repeated package support file {name}")
        seen.add(name.casefold())
    return sorted(names)


def read_bundle(name, version, read, signature=b""):
    manifest = read("Package.rxp", SOURCE_LIMIT)
    config = Parser(Path("Package.rxp"), manifest).manifest()
    if config.get("Entry") != "Package.rx":
        raise FormatError(f"{name} {version}: installed manifest requires Package.rx as its entry")
    assets = tuple((filename, read(filename, ASSET_LIMIT)) for filename in support_names(config))
    return bundle(name, version, read("Package.rx", SOURCE_LIMIT), manifest, signature, assets=assets)


def bundle(name, version, source, manifest, signature=b"", modules=(), assets=()):
    header = HEADER.match(Encoding.decode(source, f"{name} {version}/Package.rx"))
    parsed = Parser(Path("Package.rxp"), manifest).manifest()
    if not header or header.groups() != (name, version):
        raise FormatError(f"package source identity does not match {name} {version}")
    if parsed["Kind"] != "Package" or parsed["Name"] != name.rsplit(".", 1)[-1] or parsed.get("Version") != version:
        raise FormatError(f"package manifest identity does not match {name} {version}")
    if [filename for filename, _ in assets] != support_names(parsed):
        raise FormatError(f"package support files do not match {name} manifest")
    return Bundle(name, version, source, manifest, parsed, signature, modules, assets)


def official_bundle(root, name):
    manifest, config, _ = official_layout(root.resolve(), name)
    source = bounded_file(manifest.parent / config["Entry"], SOURCE_LIMIT)
    modules = tuple((filename, bounded_file(manifest.parent / filename, SOURCE_LIMIT))
                    for filename in sorted(config.get("Source", ())))
    assets = tuple((filename, bounded_file(manifest.parent / filename, ASSET_LIMIT)) for filename in support_names(config))
    return bundle(name, config["Version"], source, bounded_file(manifest, SOURCE_LIMIT), modules=modules, assets=assets)


def disk_bundle(root, name, version):
    location = contained(root, package_location(root, name, version))
    signature = contained(root, location / "Package.sig")
    return read_bundle(name, version, lambda filename, limit: bounded_file(contained(root, location / filename), limit),
                       bounded_file(signature, 4096) if signature.is_file() else b"")


def local_versions(root, name):
    directory = contained(root, package_directory(root, name))
    if not directory.is_dir():
        return []
    versions = []
    for path in directory.iterdir():
        if (not re.fullmatch(VERSION, path.name) or not path.is_dir() or path.is_symlink() or
                not all((path / filename).is_file() for filename in ("Package.rx", "Package.rxp"))):
            continue
        try:
            version_key(path.name)
            disk_bundle(root, name, path.name)
        except (FormatError, OSError):
            continue
        versions.append(path.name)
    return sorted(versions, key=version_key, reverse=True)


def usage_report(installed, manifests):
    pins = {}
    requested = {}
    for manifest in manifests:
        config = load(manifest)
        for resolution in config.get("Resolution", {}).values():
            for name, pin in resolution.get("Pin", {}).items():
                pins.setdefault(name, set()).add(pin["Resolved"])
        for name, requirement in config.get("Dependency", {}).items():
            requested.setdefault(name, set()).add(requirement["Requested"])
    records = []
    if installed.is_dir():
        for directory in sorted(installed.iterdir()):
            name = directory.name
            if not directory.is_dir() or directory.is_symlink() or not re.fullmatch(PACKAGE_NAME, name):
                continue
            for version in local_versions(installed, name):
                used = version in pins.get(name, ()) or any(compatible(version, value) for value in requested.get(name, ()))
                records.append({"Name": name, "Version": version, "Status": "Referenced" if used else "Unreferenced"})
    return records


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, msg, headers, newurl):
        return None


class Store:
    def __init__(self, installed, builtin, manifest, config):
        self.installed = installed.resolve()
        self.builtin = builtin.resolve()
        self.manifest = manifest
        self.repositories = config.get("Repository", {})
        if {"Official", "Installed"} & self.repositories.keys():
            raise FormatError("Official and Installed are reserved repository names")

    def read_remote(self, repository, tail, limit=SOURCE_LIMIT):
        config = self.repositories[repository]
        location = config["Location"].rstrip("/") + "/" + "/".join(quote(part, safe="") for part in tail)
        headers = {}
        variable = config.get("CredentialEnvironment")
        if variable:
            secret = os.environ.get(variable)
            if not secret or any(ord(char) < 32 for char in secret):
                raise FormatError(f"repository {repository} requires a valid {variable} environment variable")
            headers["Authorization"] = "Bearer " + secret
        try:
            with build_opener(NoRedirect()).open(Request(location, headers=headers), timeout=20) as response:
                data = response.read(limit + 1)
        except (OSError, URLError, ValueError) as error:
            raise FormatError(f"could not read repository {repository}") from error
        if len(data) > limit:
            raise FormatError(f"repository {repository} returned an oversized response")
        return data

    def local_source(self, alias):
        if alias == "Installed":
            return self.installed
        if alias not in self.repositories:
            raise FormatError(f"unknown repository {alias}")
        location = self.repositories[alias]["Location"]
        return None if location.startswith("https://") else (self.manifest.parent / location).resolve()

    def official(self, name):
        return official_bundle(self.builtin, name)

    def versions(self, name, alias):
        if alias == "Official":
            return [self.official(name).version]
        root = self.local_source(alias)
        if root is None:
            try:
                candidates = json.loads(self.read_remote(alias, (name, "Versions.json")))
            except (UnicodeError, ValueError) as error:
                if isinstance(error, FormatError):
                    raise
                raise FormatError(f"invalid version index from {alias}") from error
            if not isinstance(candidates, list) or not all(isinstance(value, str) for value in candidates):
                raise FormatError(f"invalid version index from {alias}")
        else:
            return local_versions(root, name)
        return sorted(set(candidates), key=version_key, reverse=True)

    def get(self, name, version, alias, installed_only=False):
        if alias == "Official":
            candidate = self.official(name)
            if candidate.version != version:
                raise FormatError(f"official package {name} {version} is unavailable")
            return candidate
        key = self.repositories.get(alias, {}).get("SigningKey")
        if key and not Trust.public_key(key):
            raise FormatError(f"invalid signing key for repository {alias}")
        root = self.installed if installed_only else self.local_source(alias)
        if root is None:
            signature = self.read_remote(alias, (name, version, "Package.sig")) if key else b""
            if len(signature) > 4096:
                raise FormatError(f"oversized package signature from {alias}")
            candidate = read_bundle(name, version, lambda filename, limit:
                                    self.read_remote(alias, (name, version, filename), limit), signature)
        else:
            candidate = disk_bundle(root, name, version)
        if key:
            Trust.verify_signature(candidate, key)
        elif candidate.signature:
            raise FormatError(f"signed package {name} requires a configured repository SigningKey")
        return candidate

    def install(self, candidate):
        from Layout import allow_package_store

        if reserved_namespace(candidate.name):
            raise FormatError(f"{candidate.name} is reserved for toolchain releases")
        allow_package_store(self.installed)
        destination = package_location(self.installed, candidate.name, candidate.version)
        allow_package_store(destination)
        self.installed.mkdir(mode=0o700, parents=True, exist_ok=True)
        contained(self.installed, destination)
        if not destination.exists():
            destination.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(prefix=".Install-", dir=destination.parent) as temp:
                staged = Path(temp) / "Package"
                staged.mkdir(mode=0o700)
                files = [("Package.rx", candidate.source), ("Package.rxp", candidate.manifest), *candidate.assets]
                if candidate.signature:
                    files.append(("Package.sig", candidate.signature))
                for name, data in files:
                    descriptor = os.open(staged / name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0), 0o600)
                    with os.fdopen(descriptor, "wb") as stream:
                        stream.write(data)
                        stream.flush()
                        os.fsync(stream.fileno())
                try:
                    staged.rename(destination)
                except OSError:
                    if not destination.is_dir():
                        raise
        try:
            installed = disk_bundle(self.installed, candidate.name, candidate.version)
        except (OSError, FormatError) as error:
            raise FormatError(f"existing package version is incomplete or invalid: {candidate.name} {candidate.version}") from error
        if installed.integrity != candidate.integrity or installed.signature != candidate.signature:
            raise FormatError(f"installed integrity mismatch for {candidate.name} {candidate.version}")
        return destination

    def resolve(self, direct, target, pins, locked=False, exact_set=True):
        selected = {}
        available = {}
        attempts = 0

        def search(pending):
            nonlocal attempts
            if not pending:
                return dict(selected)
            name, request, inherited_source, ancestors = pending[0]
            if name in ancestors:
                raise FormatError("cyclic package dependency: " + " -> ".join((*ancestors, name)))
            remaining = pending[1:]
            pin = pins.get(name)
            source = request.get("Source") or (pin or {}).get("Source") or (
                "Official" if reserved_namespace(name) else inherited_source)
            if reserved_namespace(name) and source != "Official":
                raise FormatError(f"{name} is reserved for toolchain releases and requires Official")
            if ancestors and reserved_namespace(ancestors[-1]) and source != "Official":
                raise FormatError(f"official package {ancestors[-1]} requires an Official dependency: {name}")
            exact = request.get("Resolved")
            checksum = request.get("Integrity")
            if pin:
                if source != pin["Source"] or (exact and exact != pin["Resolved"]) or (
                        checksum and checksum.lower() != pin["Integrity"].lower()):
                    raise FormatError(f"locked dependency {name} conflicts with the request; run restore --Update")
                exact, checksum = pin["Resolved"], pin["Integrity"]
            elif locked:
                raise FormatError(f"{name} is missing a resolution for {target}; run restore")
            if name in selected:
                existing, origin = selected[name]
                if (origin == source and compatible(existing.version, request["Requested"]) and
                    (not exact or existing.version == exact) and (not checksum or existing.integrity == checksum.lower())):
                    return search(remaining)
                raise FormatError(f"incompatible requests for {name}")
            if len(selected) >= 128:
                raise FormatError("dependency graph exceeds 128 packages")
            key = (name, source)
            if exact:
                versions = [exact]
            else:
                if key not in available:
                    available[key] = self.versions(name, source)
                versions = available[key]
            last_failure = None
            for version in versions:
                if not compatible(version, request["Requested"]):
                    continue
                attempts += 1
                if attempts > 2048:
                    raise FormatError("dependency resolution exceeded 2048 candidates")
                path = package_location(self.installed, name, version)
                use_install = locked or (checksum and path.is_dir() and source != "Official")
                try:
                    candidate = self.get(name, version, source, installed_only=use_install)
                except (FileNotFoundError, NotADirectoryError) as error:
                    raise FormatError(f"{name} {version} is unavailable in {source}; run restore") from error
                if checksum and candidate.integrity != checksum.lower():
                    raise FormatError(f"integrity mismatch for {name} {version}")
                selected[name] = (candidate, source)
                try:
                    children = [(child, spec, source, (*ancestors, name))
                                for child, spec in sorted(requirements(candidate.config, target).items())]
                    return search(children + remaining)
                except FormatError as error:
                    last_failure = error
                    if exact:
                        raise
                finally:
                    selected.pop(name)
            if last_failure:
                raise last_failure
            raise FormatError(f"no version of {name} satisfies {request['Requested']} in {source}")

        result = search([(name, request, "Installed", ()) for name, request in sorted(direct.items())])
        if locked and exact_set and result.keys() != pins.keys():
            raise FormatError("recorded dependencies differ from the selected graph; run restore --Update")
        return result


def resolution_records(selected):
    return {name: {"Resolved": candidate.version, "Integrity": candidate.integrity, "Source": alias}
            for name, (candidate, alias) in sorted(selected.items())}


def recorded_pins(config, target):
    return config.get("Resolution", {}).get(target, {}).get("Pin", {})


def update_resolution(manifest, parser, target, records):
    scope = ("Resolution", target)
    previous = recorded_pins(parser.manifest(), target)
    if previous == records:
        return
    eol = "\r\n" if "\r\n" in parser.source else "\n"
    encode = json.dumps
    changes = []

    def pin_line(name, values, prefix):
        fields = " ".join(f"{key} = {encode(values[key])};" for key in ("Resolved", "Integrity", "Source"))
        return f"{prefix}Pin {encode(name)} {{ {fields} }}{eol}"

    if scope in parser.ends:
        position = parser.ends[scope]
        new = [name for name in records if name not in previous]
        if new:
            line_start = parser.source.rfind("\n", 0, position) + 1
            indent = parser.source[line_start:position]
            if indent.strip():
                indent = "    "
                insertion = eol + "".join(pin_line(name, records[name], indent + "    ") for name in new) + indent
            else:
                position = line_start
                insertion = "".join(pin_line(name, records[name], indent + "    ") for name in new)
            changes.append((position, position, insertion))
        for name, fields in previous.items():
            pin = scope + ("Pin", name)
            if name not in records:
                start, end = parser.locations[pin]
                changes.append((start, end, ""))
                continue
            for key, value in records[name].items():
                if fields[key] != value:
                    start, end = parser.values[pin + (key,)]
                    changes.append((start, end, encode(value)))
    else:
        position = parser.ends[()]
        line_start = parser.source.rfind("\n", 0, position) + 1
        prefix = "" if not parser.source[line_start:position].strip() else eol
        if not prefix:
            position = line_start
        block = f'    Resolution {encode(target)} {{{eol}'
        block += "".join(pin_line(name, fields, "        ") for name, fields in records.items())
        changes.append((position, position, prefix + block + "    }" + eol))

    updated = parser.source
    for start, end, replacement in sorted(changes, reverse=True):
        updated = updated[:start] + replacement + updated[end:]
    data = updated.encode("utf-8-sig" if parser.original.startswith(b"\xef\xbb\xbf") else "utf-8")
    Parser(manifest, data).manifest()
    build = manifest.parent / "Build"
    build.mkdir(exist_ok=True)
    guard = build / (manifest.name + ".restore")
    try:
        guard.mkdir()
    except FileExistsError as error:
        raise FormatError("another restore is updating this manifest") from error
    try:
        if manifest.read_bytes() != parser.original:
            raise FormatError("manifest changed during restoration; retry")
        with tempfile.TemporaryDirectory(dir=manifest.parent) as staging:
            output = Path(staging) / manifest.name
            with output.open("wb") as stream:
                stream.write(data)
                stream.flush()
                os.fsync(stream.fileno())
            output.chmod(stat.S_IMODE(manifest.stat().st_mode))
            os.replace(output, manifest)
    finally:
        guard.rmdir()
