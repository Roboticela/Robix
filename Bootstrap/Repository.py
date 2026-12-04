"""Development checkout paths and repository layout checks."""
import json
from pathlib import Path, PurePosixPath
import re
import subprocess

from Formats import FormatError


def bootstrap_directory(root):
    directory = root / "Bootstrap"
    if not (directory / "Build.py").is_file():
        raise FormatError(f"{directory}: expected the C++ bootstrap directory")
    return directory


def bootstrap_sources(root):
    source = bootstrap_directory(root) / "Source"
    if not source.is_dir():
        raise FormatError(f"{source}: expected the C++ bootstrap source directory")
    return source


def bootstrap_headers(root):
    directory = bootstrap_directory(root) / "Include"
    if not directory.is_dir():
        raise FormatError(f"{directory}: expected the C++ bootstrap include directory")
    return directory


def bootstrap_units(root, group):
    registry = bootstrap_directory(root) / "Sources.json"
    scope = bootstrap_sources(root) if group == "Seed" else root
    data = json.loads(registry.read_text(encoding="utf-8"))
    entries = data.get(group) if isinstance(data, dict) else None
    if not isinstance(entries, list) or not entries:
        raise FormatError(f"{registry}: expected a source list for {group}")
    paths = []
    for entry in entries:
        if not isinstance(entry, str) or not re.fullmatch(
                r"(?:[A-Za-z][A-Za-z0-9]*/)+[A-Za-z][A-Za-z0-9]*\.(?:c|cpp|rx)", entry):
            raise FormatError(f"{registry}: invalid source path in {group}: {entry!r}")
        path = root / entry
        if not path.is_file() or not path.resolve().is_relative_to(scope) or path in paths:
            raise FormatError(f"{registry}: missing, external, or duplicate source {entry}")
        paths.append(path)
    return paths


def robix_source_root(root):
    source = root / "Source"
    if not source.is_dir():
        raise FormatError(f"{source}: expected the Robix-written toolchain source directory")
    return source.resolve()


def development_root(bootstrap):
    directory = Path(bootstrap).resolve()
    root = directory.parent
    if directory != bootstrap_directory(root):
        raise FormatError(f"{root}: expected the Robix development checkout")
    robix_source_root(root)
    return root


def check_git(root):
    try:
        result = subprocess.run(["git", "-C", root, "rev-parse", "--show-toplevel"],
                                capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError) as error:
        raise FormatError(f"{root}: expected an initialized Git worktree") from error
    if Path(result.stdout.rstrip()).resolve() != root.resolve():
        raise FormatError(f"{root}: Robix must be the Git worktree root")
    return root


ROOT_OWNERS = {
    "Benchmarks": "Performance maintainers",
    "Bootstrap": "Bootstrap maintainers",
    "Build": "Build tooling",
    "Distribution": "Release maintainers",
    "Documentation": "Documentation maintainers",
    "Examples": "Language maintainers",
    "Native": "Native toolchain maintainers",
    "Packages": "Package maintainers",
    "Phases": "Project maintainers",
    "Source": "Language toolchain maintainers",
    "Specifications": "Architecture maintainers",
    "Tests": "Conformance maintainers",
    "Tools": "Development tooling maintainers",
}
SOURCE_ROOTS = ("Benchmarks", "Bootstrap", "Distribution", "Documentation", "Examples", "Native",
                "Packages", "Phases", "Source", "Specifications", "Tests", "Tools")
IGNORE_PROBES = ("Build/Bootstrap/Seed.exe", "Example/Build/Cache/Tests/Receipt.json",
                 "Benchmarks/Build/Measure.exe", "Packages/Installed/Vendor.Name/1.0.0/Package.rx",
                 "Tests/__pycache__/Example.pyc", "Scratch/Transient.tmp", "Scratch/Generated.obj",
                 "Scratch/Generated.o", "Scratch/.env")
SECRET_MARKERS = {
    "private key": rb"-----BEGIN (?:OPENSSH |RSA |EC |DSA |ENCRYPTED )?PRIVATE KEY-----",
    "GitHub token": rb"(?<![A-Za-z0-9_])(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,})",
    "AWS access key": rb"(?<![A-Z0-9])(?:AKIA|ASIA)[A-Z0-9]{16}(?![A-Z0-9])",
}
CONVENTIONAL_DIRECTORIES = {
    PurePosixPath(".git"): "Git worktree metadata",
    PurePosixPath(".github"): "GitHub automation",
    PurePosixPath(".github/actions"): "GitHub action definitions",
    PurePosixPath(".github/workflows"): "GitHub workflow discovery",
    PurePosixPath(".vscode"): "Visual Studio Code workspace configuration",
}
CONVENTIONAL_FILENAMES = (
    ".editorconfig", ".gitattributes", ".gitignore", "CMakeLists.txt", "CMakePresets.json", "__init__.py",
)


def bootstrap_output(root, output):
    output = output.resolve()
    if output.is_relative_to(root):
        relative = output.relative_to(root)
        if not relative.parts or (relative.parts[0] in ROOT_OWNERS and relative.parts[0] != "Build"):
            raise FormatError(f"{output}: place bootstrap artifacts under Build or outside development sources")
    return output


def managed_paths(root):
    result = subprocess.run(["git", "-C", root, "ls-files", "--cached", "--others", "--exclude-standard", "-z"],
                            capture_output=True, check=True)
    return sorted({PurePosixPath(path) for path in result.stdout.decode("utf-8").split("\0")
                   if path and ((root / path).is_file() or (root / path).is_symlink())})


def git_paths(root, *args):
    result = subprocess.check_output(["git", "-C", root, *args])
    return [path for path in result.decode("utf-8").split("\0") if path]


def check_staged(root):
    paths = git_paths(root, "diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z")
    ignored = []
    if paths:
        checks = subprocess.run(["git", "-C", root, "check-ignore", "--no-index", "--stdin", "-z"],
                                input="\0".join([*paths, ""]).encode(), capture_output=True)
        if checks.returncode not in (0, 1):
            raise FormatError("cannot evaluate Git ignore rules")
        ignored = [name for name in checks.stdout.decode("utf-8").split("\0") if name]
    if ignored:
        raise FormatError("generated or private files staged: " + ", ".join(ignored))
    for path in paths:
        blob = subprocess.check_output(["git", "-C", root, "show", ":" + path])
        if b"\0" in blob:
            continue
        for kind, marker in SECRET_MARKERS.items():
            if re.search(marker, blob):
                raise FormatError(f"{path}: possible {kind} in staged content")
    return {"StagedFiles": len(paths)}


def source_control(root, *, tracked=False):
    untracked = git_paths(root, "ls-files", "--others", "--exclude-standard", "-z", "--", *SOURCE_ROOTS)
    ignored = git_paths(root, "ls-files", "--others", "--ignored", "--exclude-standard", "-z", "--", *SOURCE_ROOTS)
    hidden_source = [path for path in ignored if Path(path).suffix in {".cpp", ".h", ".c", ".rx", ".rxp", ".ebnf", ".py", ".md"}
                     and not ({"Build", "Installed", "StageOutput", "CMakeFiles"} & set(PurePosixPath(path).parts))]
    if hidden_source:
        raise FormatError("authoritative files are ignored: " + ", ".join(hidden_source[:8]))
    if tracked and untracked:
        raise FormatError("authoritative files must be tracked: " + ", ".join(untracked[:8]))
    result = subprocess.run(["git", "-C", root, "check-ignore", "--no-index", "--stdin"],
                            input="\n".join([*IGNORE_PROBES, ""]).encode(), capture_output=True)
    if result.returncode != 0 or set(result.stdout.decode().splitlines()) != set(IGNORE_PROBES):
        raise FormatError("Git ignore policy does not cover generated and private files")
    binaries = git_paths(root, "ls-files", "-z", "--", "*.exe", "*.dll", "*.lib", "*.a", "*.so", "*.obj", "*.o")
    if binaries:
        raise FormatError("tracked native binaries require an explicit provenance policy: " + ", ".join(binaries[:8]))
    return {"UntrackedAuthoritativeFiles": len(untracked), "IgnoredOutputPatterns": len(IGNORE_PROBES),
            "TrackedBootstrapBinaries": binaries}


def check_root_ownership(root, paths):
    roots = {path.parts[0] for path in paths if len(path.parts) > 1}
    external = {path.parts[0] for path in CONVENTIONAL_DIRECTORIES}
    missing = roots - ROOT_OWNERS.keys() - external
    if missing:
        raise FormatError(f"root directories lack owners: {', '.join(sorted(missing))}")
    architecture = root / "Specifications/Architecture/Repository.md"
    owners = dict(re.findall(r"(?m)^\| \x60([A-Z][A-Za-z0-9]*)\x60 \| ([^|\n]+?) \|", architecture.read_text(encoding="utf-8")))
    if owners != ROOT_OWNERS:
        raise FormatError("document the owner of each root directory in Specifications/Architecture/Repository.md")
    return owners


def check_directory_names(paths):
    for path in paths:
        parts = path.parts[:-1]
        pattern = r"[A-Z][A-Za-z0-9]*"
        if parts and parts[0] == "Packages":
            pattern += r"(?:\.[A-Z][A-Za-z0-9]*)*"
        for index, part in enumerate(parts):
            directory = PurePosixPath(*parts[:index + 1])
            if directory not in CONVENTIONAL_DIRECTORIES and not re.fullmatch(pattern, part):
                raise FormatError(f"{directory}: Robix-managed directory names must use PascalCase")


def check_repository(root, *, tracked=False):
    root = check_git(root)
    paths = managed_paths(root)
    check_directory_names(paths)
    return {"Root": str(root), "BootstrapOutput": str(bootstrap_output(root, root / "Build/Bootstrap")),
            "RootOwners": check_root_ownership(root, paths),
            "ConventionalDirectories": {path.as_posix(): use for path, use in CONVENTIONAL_DIRECTORIES.items()},
            "ConventionalFilenames": list(CONVENTIONAL_FILENAMES),
            "SourceControl": source_control(root, tracked=tracked)}
