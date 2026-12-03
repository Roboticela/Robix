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

from Formats import FormatError, Parser
from Packages import HEADER, PACKAGE_NAME, SOURCE_LIMIT, VERSION
import Targets
import Trust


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
    if not re.fullmatch(PACKAGE_NAME, name):
        raise FormatError("expected a qualified package name")
    version_key(version)
    return root / name / version


def contained(root, path):
    root = root.resolve()
    resolved = path.resolve()
    if not resolved.is_relative_to(root):
        raise FormatError("package path escapes its repository")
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

    @property
    def integrity(self):
        digest = hashlib.sha256()
        for part in (self.manifest, self.source):
            digest.update(len(part).to_bytes(8, "big"))
            digest.update(part)
        return "sha256:" + digest.hexdigest()


def bundle(name, version, source, manifest, signature=b""):
    try:
        header = HEADER.match(source.decode("ascii"))
        parsed = Parser(Path("Package.rxp"), manifest).manifest()
    except UnicodeError as error:
        raise FormatError("invalid package source or manifest encoding") from error
    if not header or header.groups() != (name, version):
        raise FormatError(f"package source identity does not match {name} {version}")
    if parsed["Kind"] != "Package" or parsed["Name"] != name.rsplit(".", 1)[-1] or parsed.get("Version") != version:
        raise FormatError(f"package manifest identity does not match {name} {version}")
    return Bundle(name, version, source, manifest, parsed, signature)


def disk_bundle(root, name, version):
    location = contained(root, package_location(root, name, version))
    signature = contained(root, location / "Package.sig")
    return bundle(name, version, bounded_file(contained(root, location / "Package.rx"), SOURCE_LIMIT),
                  bounded_file(contained(root, location / "Package.rxp"), SOURCE_LIMIT),
                  bounded_file(signature, 4096) if signature.is_file() else b"")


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

    def read_remote(self, repository, tail):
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
                data = response.read(SOURCE_LIMIT + 1)
        except (OSError, URLError, ValueError) as error:
            raise FormatError(f"could not read repository {repository}") from error
        if len(data) > SOURCE_LIMIT:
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
        if not re.fullmatch(PACKAGE_NAME, name) or not name.startswith("Robix."):
            raise FormatError(f"{name} is not an official package")
        source = contained(self.builtin, self.builtin.joinpath(*name.split(".")).with_suffix(".rx"))
        if not source.is_file():
            raise FormatError(f"official package {name} is unavailable")
        manifest = bounded_file(source.with_suffix(".rxp"), SOURCE_LIMIT)
        version = Parser(source.with_suffix(".rxp"), manifest).manifest().get("Version", "")
        return bundle(name, version, bounded_file(source, SOURCE_LIMIT), manifest)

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
            directory = contained(root, root / name)
            candidates = [path.name for path in directory.iterdir() if path.is_dir() and re.fullmatch(VERSION, path.name)] if directory.is_dir() else []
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
            candidate = bundle(name, version, self.read_remote(alias, (name, version, "Package.rx")),
                               self.read_remote(alias, (name, version, "Package.rxp")), signature)
        else:
            candidate = disk_bundle(root, name, version)
        if key:
            Trust.verify_signature(candidate, key)
        elif candidate.signature:
            raise FormatError(f"signed package {name} requires a configured repository SigningKey")
        return candidate

    def install(self, candidate):
        destination = package_location(self.installed, candidate.name, candidate.version)
        self.installed.mkdir(parents=True, exist_ok=True)
        contained(self.installed, destination)
        if not destination.exists():
            destination.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
                staged = Path(temp) / "Package"
                staged.mkdir()
                (staged / "Package.rx").write_bytes(candidate.source)
                (staged / "Package.rxp").write_bytes(candidate.manifest)
                if candidate.signature:
                    (staged / "Package.sig").write_bytes(candidate.signature)
                try:
                    staged.rename(destination)
                except OSError:
                    if not destination.is_dir():
                        raise
        installed = disk_bundle(self.installed, candidate.name, candidate.version)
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
                "Official" if name.startswith("Robix.") else inherited_source)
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
