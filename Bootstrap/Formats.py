"""File roles and the declarative bootstrap .rxp format."""
import json
from pathlib import Path
import re


class FormatError(ValueError):
    pass


def source_role(path):
    if path.suffix in {".rxu", ".rx3d"}:
        raise FormatError(f"{path}: reserved for future development")
    if path.suffix != ".rx":
        raise FormatError(f"{path}: Robix source must use .rx or .test.rx")
    return "Test" if path.name.endswith(".test.rx") else "Source"


# Only identifiers, JSON strings and structural delimiters are meaningful.
TOKEN = re.compile(r'\s+|//[^\n]*|"(?:[^"\\\x00-\x1f]|\\.)*"|[A-Za-z_][A-Za-z_0-9]*|[{}=;]')
IDENT = re.compile(r"[A-Za-z_][A-Za-z_0-9]*\Z")
REPEATED = {"Test", "SyntaxExtension", "CompilerExtension", "Member", "MemoryCheck", "Benchmark"}
ROLES = {
    "Project": {"Entry", "Test", "SyntaxExtension", "CompilerExtension", "Dependency", "StackBudget", "GrowthPolicy", "NativeProfile"},
    "Package": {"Entry", "Test", "SyntaxExtension", "CompilerExtension", "Dependency", "Version", "StackBudget",
                "GrowthPolicy", "NativeProfile", "Documentation", "MemoryCheck", "Benchmark"},
    "Workspace": {"Member"},
    "Dependency": {"Requested", "Resolved", "Integrity", "Target"},
    "Target": {"Requested", "Resolved", "Integrity"},
}


class Parser:
    def __init__(self, path):
        self.path = path
        self.source = path.read_text(encoding="utf-8-sig")
        self.pos = 0
        self.advance()

    def fail(self, message):
        line = self.source.count("\n", 0, self.start) + 1
        raise FormatError(f"{self.path}:{line}: {message}")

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
        if not value or "\x00" in value:
            self.fail("expected a nonempty string without NUL")
        self.advance()
        return value

    def block(self, kind):
        self.take("{")
        result = {}
        while self.token != "}":
            key = self.name()
            if key not in ROLES[kind]:
                self.fail(f"unknown {kind} property {key!r}")
            if key in {"Dependency", "Target"}:
                name = self.name() if key == "Dependency" else self.string()
                group = result.setdefault(key, {})
                if name in group:
                    self.fail(f"duplicate {key} {name!r}")
                group[name] = self.block(key)
            else:
                self.take("=")
                value = self.string()
                self.take(";")
                if key in REPEATED:
                    values = result.setdefault(key, [])
                    if value in values:
                        self.fail(f"duplicate {key} {value!r}")
                    values.append(value)
                elif key in result:
                    self.fail(f"duplicate {key}")
                else:
                    result[key] = value
        self.take("}")
        if kind == "Dependency" and "Requested" not in result:
            self.fail("dependency requires a Requested version")
        if kind in {"Dependency", "Target"}:
            if ("Resolved" in result) != ("Integrity" in result):
                self.fail("record Resolved and Integrity together")
            if "Integrity" in result and not re.fullmatch(r"sha256:[0-9a-fA-F]{64}", result["Integrity"]):
                self.fail("Integrity must be sha256 followed by a colon and 64 hex digits")
        return result

    def manifest(self):
        kind = self.name()
        if kind not in {"Project", "Package", "Workspace"}:
            self.fail("expected Project, Package or Workspace")
        name = self.name()
        fields = self.block(kind)
        self.take("")
        return {"Kind": kind, "Name": name, **fields}


def check_sidecars(directory, standalone=False):
    for entry in directory.iterdir():
        name = entry.name.lower()
        if standalone and not (name.endswith(".rxlock") or name.startswith("robix.")):
            continue
        separate_deps = entry.suffix.lower() in {".json", ".toml", ".yaml", ".yml", ".ini", ".xml"} and (
            entry.stem.lower() in {"dependencies", "deps", "robix.dependencies", "robix.deps"})
        if entry.is_file() and (separate_deps or name.endswith((".rxlock", ".lock")) or name in {
            ".rxlock", "robix.lock", "package-lock.json", "packages.lock.json",
            "robix.dependencies", "robix.dependencies.json", "dependencies.json"
        }):
            raise FormatError(f"{entry}: store Robix dependency and lock records inside the project .rxp")


def load(path, ancestors=()):
    if path.suffix != ".rxp":
        raise FormatError(f"{path}: project, package and workspace manifests require .rxp")
    path = path.resolve()
    if path in ancestors:
        raise FormatError(f"{path}: cyclic workspace membership")
    check_sidecars(path.parent)
    config = Parser(path).manifest()
    if "NativeProfile" in config and config["NativeProfile"] not in {
        "Debug", "Development", "Release", "MinSize", "RealTime"
    }:
        raise FormatError(f"{path}: unknown NativeProfile")
    if "GrowthPolicy" in config and config["GrowthPolicy"] != "Strict":
        raise FormatError(f"{path}: GrowthPolicy must be Strict")
    if "StackBudget" in config and not re.fullmatch(r"[1-9][0-9]{0,18}", config["StackBudget"]):
        raise FormatError(f"{path}: StackBudget requires a positive byte count")
    for key in ("Entry", "Test", "SyntaxExtension", "CompilerExtension", "MemoryCheck", "Benchmark"):
        values = config.get(key, [])
        for value in [values] if isinstance(values, str) else values:
            file = path.parent / value
            role = source_role(file)
            is_test = key in {"Test", "MemoryCheck"}
            if is_test != (role == "Test"):
                raise FormatError(f"{file}: {key} requires " + (".test.rx" if is_test else "ordinary .rx source"))
            if not file.is_file():
                raise FormatError(f"{file}: missing {key} file")
    if "Documentation" in config and not (path.parent / config["Documentation"]).is_file():
        raise FormatError(f"{path}: missing Documentation file")
    for member in config.get("Member", []):
        load(path.parent / member, (*ancestors, path))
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
