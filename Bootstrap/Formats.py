"""File roles and the declarative bootstrap .rxp format."""
import json
import os
from pathlib import Path, PureWindowsPath
import re
import unicodedata
from urllib.parse import urlsplit
import Encoding
import Trust


class FormatError(ValueError):
    pass


DEFERRED_FRONTENDS = (".rxu", ".rx3d")
PROJECT_KINDS = {
    "Application": ("Console", "Network", "Window"),
    "Canvas": (),
    "Bedrock": ("Kernel", "OS", "BIOS", "Driver", "Bootloader", "Firmware"),
}
PROJECT_DIRECTORIES = ("SourceDirectory", "TestDirectory", "AssetsDirectory", "ToolsDirectory")
DISCOVERY_EXCLUDED = {"build", "packages"}


def source_role(path):
    if path.suffix in DEFERRED_FRONTENDS:
        raise FormatError(f"{path}: reserved for future development")
    if path.suffix != ".rx":
        raise FormatError(f"{path}: Robix source must use .rx or .test.rx")
    return "Test" if path.name.endswith(".test.rx") else "Source"


# Only identifiers, JSON strings and structural delimiters are meaningful.
TOKEN = re.compile(r'[ \t\r\n]+|//[^\n]*|"(?:[^"\\\x00-\x1f]|\\.)*"|[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*|[{}=;]')
IDENT = re.compile(r"[A-Za-z_][A-Za-z_0-9]*\Z")
QUALIFIED = re.compile(r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*\Z")
MANIFEST_VERSION = re.compile(r"(?:0|[1-9][0-9]{0,9})(?:\.(?:0|[1-9][0-9]{0,9})){1,2}\Z")
TOOLCHAIN_VERSION = re.compile(r"(?:0|[1-9][0-9]{0,9})(?:\.(?:0|[1-9][0-9]{0,9})){1,3}\Z")
REPEATED = {"Test", "TestInput", "SyntaxExtension", "CompilerExtension", "Member", "MemoryCheck", "Benchmark",
            "LinkObject", "StartupObject", "StartupAssembly", "WholeArchive", "LinkArgument", "LinkArtifact", "LibraryDirectory", "Input", "Argument", "DependsOn", "ForTarget",
            "License", "Attribution", "SourceDirectory", "TestDirectory", "RequireFeature", "ForProcessorFeature"}
BUILD = {"NativeProfile", "Cpu", "StackBudget", "GrowthPolicy", "Lto", "LinkObject", "StartupObject", "StartupAssembly", "ImageFormat", "WholeArchive", "LinkArgument", "ToolchainFile",
         "Runtime", "Allocator", "Linker", "Sdk", "Sysroot", "LibraryDirectory", "EntryPoint", "LinkerScript", "Relocation", "PIE", "CodeModel",
         "DebugInfo", "LinkMap", "ProcessorFeatures"}
ARTIFACT = (BUILD - {"ToolchainFile"}) | {"Entry", "Emit", "Output", "DependsOn", "LinkArtifact", "ForTarget",
                                         "Freestanding", "EntryPoint", "ForProcessorFeature"}
TASK = {"Command", "Argument", "Input", "Output", "DependsOn", "ForTarget"}
COMMON = BUILD | {"Entry", "Test", "TestInput", "SyntaxExtension", "CompilerExtension", "Dependency",
                  "Repository", "Resolution", "Target", "Artifact", "Task"}
ROLES = {
    "Project": COMMON | {"FormatVersion", "Version", "Category", "Kind", "DefaultTarget", "Source",
                         "Layout", "TemplateStatus", *PROJECT_DIRECTORIES},
    "Package": COMMON | {"FormatVersion", "Version", "Documentation", "MemoryCheck", "Benchmark", "Source",
                         "License", "Attribution", "NativeArtifact"},
    "Workspace": {"FormatVersion", "Version", "Member", "ToolchainFile"},
    "Toolchain": BUILD - {"ToolchainFile"} | {"FormatVersion", "Version", "HostTarget", "TargetTriple", "LLVMVersion",
                                             "LanguageEdition", "RuntimeAbi", "ReleaseChannel", "ManifestSchema",
                                             "BootstrapAbi", "DistributionLayout", "PackageVersionScheme"},
    "Dependency": {"Requested", "Resolved", "Integrity", "Source", "Target"},
    "DependencyTarget": {"Requested", "Resolved", "Integrity", "Source"},
    "Target": BUILD,
    "Repository": {"Location", "CredentialEnvironment", "SigningKey"},
    "Resolution": {"Pin"},
    "Pin": {"Resolved", "Integrity", "Source"},
    "Artifact": ARTIFACT | {"Target"},
    "ArtifactTarget": ARTIFACT,
    "Task": TASK | {"Target"},
    "TaskTarget": TASK,
    "NativeArtifact": {"File", "Role", "TargetName", "LoaderName", "RuntimeAbi", "RequireFeature"},
}
BLOCKS = {"Dependency", "Target", "Repository", "Resolution", "Pin", "Artifact", "Task", "NativeArtifact"}
PATH_FIELDS = {
    "Entry", "Source", "SourceDirectory", "Test", "TestDirectory", "TestInput", "AssetsDirectory",
    "ToolsDirectory", "SyntaxExtension", "CompilerExtension", "Member", "MemoryCheck", "Benchmark",
    "LinkObject", "StartupObject", "StartupAssembly", "WholeArchive", "LibraryDirectory", "Output", "Input", "ToolchainFile", "Sdk", "Sysroot", "LinkerScript",
    "Documentation", "License", "Attribution", "File",
}
RESERVED_SECTIONS = {"Compilation", "Diagnostics"}
INLINE_SECRET = re.compile(
    r"^\s*(?:--?(?:password|passphrase|token|api[-_]?key|secret)(?=\s|=|$)|"
    r"(?:password|token|api[-_]?key|secret)=|(?:proxy-)?authorization:\s*(?:basic|bearer)\s+)", re.IGNORECASE
)


class Parser:
    def __init__(self, path, data=None):
        self.path = path
        self.original = path.read_bytes() if data is None else data
        self.source = Encoding.decode(self.original, path)
        self.locations = {}
        self.ends = {}
        self.values = {}
        self.pos = 0
        self.advance()

    def fail(self, message):
        line = self.source.count("\n", 0, self.start) + 1
        column = self.start - self.source.rfind("\n", 0, self.start)
        raise FormatError(f"{self.path}:{line}:{column}: {message}")

    def advance(self):
        while True:
            self.start = self.pos
            if self.pos == len(self.source):
                self.token = ""
                return
            match = TOKEN.match(self.source, self.pos)
            if not match:
                self.fail("unexpected configuration character")
            self.pos = match.end()
            self.token = match[0]
            if not (self.token.isspace() or self.token.startswith("//")):
                return

    def take(self, expected=None):
        result = self.token
        if expected is not None and expected != result:
            self.fail(f"expected {expected!r}, found {result!r}")
        self.advance()
        return result

    def name(self):
        if not IDENT.fullmatch(self.token):
            self.fail("expected a declaration name")
        return self.take()

    def string(self):
        if not self.token.startswith('"'):
            self.fail("expected a quoted string")
        try:
            value = json.loads(self.token)
        except ValueError:
            self.fail("invalid quoted string")
        if not value or "\x00" in value or any(0xd800 <= ord(char) <= 0xdfff for char in value):
            self.fail("expected a nonempty Unicode scalar string without NUL")
        self.advance()
        return value

    def block(self, kind, scope=()):
        self.take("{")
        result = {}
        while self.token != "}":
            start = self.start
            key = self.name()
            if key in RESERVED_SECTIONS and kind in {"Project", "Package", "Workspace", "Toolchain", "Target"}:
                self.fail(f"{key} is reserved in .rxp for Phase 49")
            if key not in ROLES[kind]:
                self.fail(f"unknown {kind} property {key!r}")
            if key in BLOCKS:
                if key in {"Target", "Resolution"} or self.token.startswith('"'):
                    name = self.string()
                elif key in {"Dependency", "Pin"}:
                    name = self.take()
                else:
                    name = self.name()
                if key not in {"Target", "Resolution"} and not QUALIFIED.fullmatch(name):
                    self.fail(f"invalid {key} name")
                if key in {"Target", "Resolution"} and not re.fullmatch(r"[A-Za-z0-9_.-]+", name):
                    self.fail(f"invalid {key} target")
                group = result.setdefault(key, {})
                if name in group:
                    self.fail(f"duplicate {key} {name!r}")
                child = scope + (key, name)
                role = kind + key if key == "Target" and kind in {"Dependency", "Artifact", "Task"} else key
                group[name] = self.block(role, child)
                self.locations[child] = (start, self.ends[child] + 1)
            else:
                self.take("=")
                value_span = (self.start, self.pos)
                value = self.string()
                if key in PATH_FIELDS and not (key == "Source" and kind not in {"Project", "Package"}):
                    value = value.replace("\\", "/")
                self.take(";")
                if key == "FormatVersion":
                    from Release import METADATA
                    if value != METADATA["ManifestSchema"]:
                        self.fail(f"unsupported FormatVersion {value!r}; expected {METADATA['ManifestSchema']!r}")
                if key == "Version":
                    pattern = TOOLCHAIN_VERSION if kind == "Toolchain" else MANIFEST_VERSION
                    if not pattern.fullmatch(value) or any(int(part) > 0xffffffff for part in value.split(".")):
                        count = "two to four" if kind == "Toolchain" else "two or three"
                        self.fail(f"Version requires {count} canonical unsigned 32-bit components")
                if key in {"Argument", "LinkArgument"} and INLINE_SECRET.search(value):
                    self.fail("pass task and linker credentials through the environment")
                if key in REPEATED or (key == "Source" and kind in {"Project", "Package"}):
                    values = result.setdefault(key, [])
                    if value in values and key not in {"Argument", "LinkArgument"}:
                        self.fail(f"duplicate {key} {value!r}")
                    values.append(value)
                elif key in result:
                    self.fail(f"duplicate {key}")
                else:
                    result[key] = value
                    self.values[scope + (key,)] = value_span
        self.ends[scope] = self.start
        self.take("}")
        if kind == "Dependency" and "Requested" not in result:
            self.fail("dependency requires a Requested version")
        if kind in {"Dependency", "DependencyTarget", "Pin"}:
            if "Source" in result and not IDENT.fullmatch(result["Source"]):
                self.fail("Source must name a repository alias")
            if ("Resolved" in result) != ("Integrity" in result):
                self.fail("record Resolved and Integrity together")
            if "Integrity" in result and not re.fullmatch(r"sha256:[0-9a-fA-F]{64}", result["Integrity"]):
                self.fail("Integrity must be sha256 followed by a colon and 64 hex digits")
        if kind == "Pin" and not {"Resolved", "Integrity", "Source"} <= result.keys():
            self.fail("Pin requires Resolved, Integrity and Source")
        return result

    def manifest(self):
        kind = self.name()
        if kind not in {"Project", "Package", "Workspace", "Toolchain"}:
            self.fail("expected Project, Package, Workspace or Toolchain")
        name = self.name()
        fields = self.block(kind)
        self.take("")
        if "Kind" in fields:
            fields["ProjectKind"] = fields.pop("Kind")
        return {"Kind": kind, "Name": name, **fields}


def check_sidecars(directory, standalone=False):
    for entry in directory.iterdir():
        name = entry.name.lower().lstrip(".")
        if standalone and not (name == "rxlock" or name.endswith(".rxlock") or name.startswith("robix.")):
            continue
        separate_deps = entry.suffix.lower() in {".json", ".toml", ".yaml", ".yml", ".ini", ".xml"} and (
            entry.stem.lower().lstrip(".") in {"dependencies", "deps", "robix.dependencies", "robix.deps"})
        separate_configuration = entry.suffix.lower() in {".json", ".toml", ".yaml", ".yml", ".ini", ".xml"} and (
            entry.stem.lower().lstrip(".") in {"robix", "robix.compilation", "robix.diagnostics", "robix.parser",
                                             "robix.package", "package", "package.config"})
        if entry.is_file() and separate_configuration:
            raise FormatError(f"{entry}: Robix compilation and diagnostic settings belong in .rxp")
        if entry.is_file() and (separate_deps or name.endswith((".rxlock", ".lock")) or name in {
                "rxlock", "lock", "robix.lock", "package-lock.json", "packages.lock.json",
            "robix.dependencies", "robix.dependencies.json", "dependencies.json"
        }):
            raise FormatError(f"{entry}: store Robix dependency and lock records inside the project .rxp")


def native_artifacts(config):
    from Targets import TARGETS, feature_settings

    files = set()
    for name, artifact in config.get("NativeArtifact", {}).items():
        file, role, target_name = (artifact.get(key, "") for key in ("File", "Role", "TargetName"))
        target = TARGETS.get(target_name)
        formats = {library.role: {library.suffix} for library in target.library_formats} if target else {}
        formats["Object"] = {".obj", ".o"} if target and target.object_format == "COFF" else {".o"}
        loader = artifact.get("LoaderName", "")
        qualified = file.split(".")
        extension = Path(file).suffix
        if (not target or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", file) or file.casefold() in files or
                extension not in formats.get(role, ()) or len(qualified) < 3 or
                qualified[-(3 if extension == ".lib" else 2)] != target_name or
                (extension == ".lib" and qualified[-2] != role) or
                ("LoaderName" in artifact and (role != "Shared" or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", loader)
                 or (Path(loader).suffix not in formats["Shared"] and
                     (target.system == "Windows" or not re.search(r"\.so(?:\.\d+)+$", loader)))))):
            raise FormatError(f"NativeArtifact {name} requires a unique file, supported role, and named target")
        files.add(file.casefold())
        if "RuntimeAbi" in artifact and (role != "Shared" or
                not re.fullmatch(r"[1-9][0-9]{0,8}", artifact["RuntimeAbi"])):
            raise FormatError(f"NativeArtifact {name} RuntimeAbi requires a shared image and a positive ABI version")
        feature_settings(target, ",".join("+" + feature for feature in artifact.get("RequireFeature", ())))
    return config.get("NativeArtifact", {}).values()


def check_package_files(path, config):
    leaf = config["Name"]
    if path.name not in {f"{leaf}.rxp", "Package.rxp"} and not path.stem.endswith("." + leaf):
        raise FormatError(f"{path}: package manifest filename must identify Package {leaf}")
    for key in ("Entry", "Source", "Test", "MemoryCheck", "Benchmark"):
        values = config.get(key, ())
        for value in (values,) if isinstance(values, str) else values:
            suffix = ".test.rx" if key in {"Test", "MemoryCheck"} else ".rx"
            if not re.fullmatch(r"[A-Z][A-Za-z0-9]*" + re.escape(suffix), Path(value).name):
                raise FormatError(f"{path}: {key} requires a PascalCase {suffix} filename")
    for filename in (*config.get("License", ()), *config.get("Attribution", ()),
                     *(artifact["File"] for artifact in native_artifacts(config))):
        candidate = path.parent / filename
        if candidate.parent != path.parent or candidate.is_symlink() or not candidate.is_file():
            raise FormatError(f"{path}: package support file must be a local regular file: {filename}")


def path_key(name):
    return unicodedata.normalize("NFC", name).casefold()


def checked_names(directory, names):
    seen = {}
    for name in names:
        key = path_key(name)
        if key in seen and seen[key] != name:
            raise FormatError(f"{directory}: colliding filenames {seen[key]!r} and {name!r}")
        seen[key] = name


def within(root, relative, role):
    candidate = root / relative
    if os.name != "nt" and PureWindowsPath(relative).drive:
        raise FormatError(f"{role} uses a Windows drive on this host: {relative}")
    try:
        resolved = candidate.resolve()
    except (OSError, RuntimeError) as error:
        raise FormatError(f"{role} cannot resolve {candidate}: {error}") from error
    if not resolved.is_relative_to(root.resolve()):
        raise FormatError(f"{role} must stay within {root}")
    return resolved


def discovery_error(error):
    raise FormatError(f"cannot discover project files: {error}") from error


def project_directory(root, relative, role):
    requested = Path(relative)
    directory = root / requested
    if requested.anchor or ".." in requested.parts or not directory.is_relative_to(root):
        raise FormatError(f"{role} must name a directory inside the project: {relative}")
    if (within(root, requested, role) != directory or directory.is_symlink() or
            any(part.startswith(".") or part.casefold() in DISCOVERY_EXCLUDED for part in requested.parts)):
        raise FormatError(f"{role} requires a local, unlinked project directory: {relative}")
    if not directory.is_dir():
        raise FormatError(f"{role} directory is missing or inaccessible: {directory}")
    return directory


def project_files(root, config, role):
    """Combine explicit files and opted-in project directories in stable order."""
    files = [(root / relative).resolve() for relative in config.get(role, ())]
    folders = config.get(role + "Directory", ())
    auxiliary = {root / config[key] for key in ("AssetsDirectory", "ToolsDirectory") if config.get(key)}
    if role == "Source":
        auxiliary.update(root / relative for relative in config.get("TestDirectory", ()))
    for relative in folders:
        directory = project_directory(root, relative, role + "Directory")
        for parent, children, names in os.walk(directory, onerror=discovery_error):
            current = Path(parent)
            if current != root and any(name.endswith(".rxp") for name in names):
                children.clear()
                continue
            checked_names(current, children + names)
            children[:] = sorted(name for name in children if not name.startswith(".") and
                                 name.casefold() not in DISCOVERY_EXCLUDED and current / name not in auxiliary and
                                 not (current / name).is_symlink() and (current / name).resolve() == current / name)
            for name in sorted(names):
                if name.startswith(".") or not name.endswith(".rx"):
                    continue
                file = current / name
                if source_role(file) == role and file.is_file() and not file.is_symlink() and file.resolve() == file:
                    files.append(file)
    return list(dict.fromkeys(files))


def project_sources(root, config, entry_path=None):
    primary = (root / config["Entry"]).resolve() if config.get("Entry") else None
    return [path for path in project_files(root, config, "Source") if path not in {primary, entry_path}]


def load(path, ancestors=(), validate_tests=True):
    if path.suffix != ".rxp":
        raise FormatError(f"{path}: project, package and workspace manifests require .rxp")
    path = path.resolve()
    if path in ancestors:
        raise FormatError(f"{path}: cyclic workspace membership")
    check_sidecars(path.parent)
    config = Parser(path).manifest()
    if config["Kind"] == "Package":
        check_package_files(path, config)
    if config["Kind"] == "Project":
        category = config.get("Category", "Application")
        if category not in PROJECT_KINDS:
            raise FormatError(f"{path}: Category must be Application, Canvas or Bedrock")
        project_kind = config.get("ProjectKind", "Console" if category == "Application" else None)
        if (category == "Bedrock" and not project_kind) or (project_kind and project_kind not in PROJECT_KINDS[category]):
            raise FormatError(f"{path}: invalid project Kind for {category}")
        if "Layout" in config and (config["Layout"] != "Standard" or path.name != f"{config['Name']}.rxp"):
            raise FormatError(f"{path}: a standard project requires Layout = \"Standard\" in {config['Name']}.rxp")
        if "TemplateStatus" in config and (category != "Bedrock" or config["TemplateStatus"] != "Reserved"):
            raise FormatError(f"{path}: TemplateStatus = \"Reserved\" identifies a reserved Bedrock scaffold")
        for role in PROJECT_DIRECTORIES:
            values = config.get(role, ())
            for relative in (values,) if isinstance(values, str) else values:
                if role != "TestDirectory" or validate_tests:
                    project_directory(path.parent, relative, role)
        if "DefaultTarget" in config:
            from Targets import identify
            if identify(config["DefaultTarget"]) is None:
                raise FormatError(f"{path}: unknown DefaultTarget {config['DefaultTarget']}")
    for repository in config.get("Repository", {}).values():
        location = repository.get("Location", "")
        if not location or any(ord(char) < 32 for char in location):
            raise FormatError(f"{path}: Repository requires a valid Location")
        if "://" in location:
            url = urlsplit(location)
            if url.scheme != "https" or not url.hostname or url.username or url.password or url.query or url.fragment:
                raise FormatError(f"{path}: use an HTTPS repository URL without credentials, query or fragment")
        credential = repository.get("CredentialEnvironment")
        if credential and not IDENT.fullmatch(credential):
            raise FormatError(f"{path}: CredentialEnvironment requires an environment variable name")
        if credential and "://" not in location:
            raise FormatError(f"{path}: CredentialEnvironment applies to HTTPS repositories")
        if "SigningKey" in repository and not Trust.public_key(repository["SigningKey"]):
            raise FormatError(f"{path}: SigningKey requires an OpenSSH Ed25519 public key without a comment")
    def validate(settings):
        for field, choices in (("Relocation", {"Auto", "Static", "PIC"}), ("PIE", {"Auto", "On", "Off"}),
                               ("CodeModel", {"Default", "Small", "Large"})):
            if field in settings and settings[field] not in choices:
                raise FormatError(f"{path}: invalid {field} selection")
        if "ImageFormat" in settings and settings["ImageFormat"] not in {"Raw", "IntelHex"}:
            raise FormatError(f"{path}: ImageFormat must be Raw or IntelHex")
        if "Runtime" in settings and settings["Runtime"] not in {"Hosted", "Freestanding"}:
            raise FormatError(f"{path}: Runtime must be Hosted or Freestanding")
        if "Allocator" in settings and settings["Allocator"] not in {"System", "None", "External"}:
            raise FormatError(f"{path}: Allocator must be System, None or External")
        if settings.get("Category") == "Bedrock" and settings.get("Runtime") == "Hosted":
            raise FormatError(f"{path}: Bedrock requires a Freestanding Runtime")
        if "NativeProfile" in settings and settings["NativeProfile"] not in {
            "Debug", "Development", "Release", "MinSize", "RealTime"
        }:
            raise FormatError(f"{path}: unknown NativeProfile")
        if "Cpu" in settings and not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9-]*", settings["Cpu"]):
            raise FormatError(f"{path}: invalid Cpu name")
        if "GrowthPolicy" in settings and settings["GrowthPolicy"] != "Strict":
            raise FormatError(f"{path}: GrowthPolicy must be Strict")
        if "StackBudget" in settings and not re.fullmatch(r"[1-9][0-9]{0,18}", settings["StackBudget"]):
            raise FormatError(f"{path}: StackBudget requires a positive byte count")
        for boolean in ("Lto", "Freestanding", "DebugInfo", "LinkMap"):
            if boolean in settings and settings[boolean] not in {"True", "False"}:
                raise FormatError(f"{path}: {boolean} requires True or False")
        for field in ("Target", "Artifact"):
            for override in settings.get(field, {}).values():
                validate(override)
    validate(config)
    if config.get("Category") == "Bedrock":
        for settings in (config, *config.get("Target", {}).values(), *config.get("Artifact", {}).values(),
                         *(override for job in config.get("Artifact", {}).values() for override in job.get("Target", {}).values())):
            if settings.get("Runtime") == "Hosted" or settings.get("Allocator") == "System":
                raise FormatError(f"{path}: Bedrock requires Freestanding with a None or External allocator")
    if "Source" in config:
        seen = {(path.parent / config["Entry"]).resolve()} if config.get("Entry") else set()
        for relative in config["Source"]:
            file = (path.parent / relative).resolve()
            if Path(relative).is_absolute() or not file.is_relative_to(path.parent) or source_role(file) != "Source":
                raise FormatError(f"{path}: Source requires an ordinary .rx file inside the project")
            if not file.is_file() or file in seen:
                raise FormatError(f"{path}: missing or duplicate Source file {relative}")
            seen.add(file)
    for key in ("Entry", "Test", "SyntaxExtension", "CompilerExtension", "MemoryCheck", "Benchmark"):
        if not validate_tests and key in {"Test", "MemoryCheck"}:
            continue
        values = config.get(key, [])
        for value in [values] if isinstance(values, str) else values:
            file = within(path.parent, value, key) if config["Kind"] == "Project" else path.parent / value
            role = source_role(file)
            is_test = key in {"Test", "MemoryCheck"}
            if is_test != (role == "Test"):
                raise FormatError(f"{file}: {key} requires " + (".test.rx" if is_test else "ordinary .rx source"))
            if not file.is_file():
                raise FormatError(f"{file}: missing {key} file")
    if "Documentation" in config and not (path.parent / config["Documentation"]).is_file():
        raise FormatError(f"{path}: missing Documentation file")
    for relative in config.get("TestInput", []):
        if not (path.parent / relative).is_file():
            raise FormatError(f"{path}: missing TestInput file")
    for member in config.get("Member", []):
        load(path.parent / member, (*ancestors, path), validate_tests)
    toolchains = [config.get("ToolchainFile"), *(value.get("ToolchainFile") for value in config.get("Target", {}).values())]
    for relative in filter(None, toolchains):
        toolchain = load(path.parent / relative, (*ancestors, path))
        if toolchain["Kind"] != "Toolchain":
            raise FormatError(f"{path}: ToolchainFile must select a Toolchain manifest")
    return config


def entry(path):
    if path.suffix != ".rxp":
        source_role(path)
        check_sidecars(path.parent, standalone=True)
        for parent in path.resolve().parents:
            manifests = sorted(parent.glob("*.rxp"))
            if manifests:
                for manifest in manifests:
                    load(manifest)
                break
        return path
    config = load(path)
    if config["Kind"] == "Workspace":
        raise FormatError(f"{path}: select a member .rxp to compile or interpret")
    if "Entry" not in config:
        raise FormatError(f"{path}: missing Entry")
    return path.parent / config["Entry"]
