"""Load the Robix-written development toolchain's project sources."""
import re

import Components
from Formats import FormatError, load
import Packages
from Repository import robix_source_root


def implementation_files(root):
    directory = robix_source_root(root)
    return sorted(path for path in directory.rglob("*") if path.is_file() and
                  "Build" not in path.relative_to(directory).parts[:-1])


def check_source_formats(root):
    directory = robix_source_root(root)
    for path in implementation_files(root):
        in_tests = path.relative_to(directory).parts[0] == "Tests"
        if path.suffix == ".rx" and path.name.endswith(".test.rx") != in_tests:
            raise FormatError(f"{path.relative_to(directory)}: use .test.rx for Robix implementation tests under Source/Tests")
        if path.suffix in {".rx", ".rxp", ".md"}:
            continue
        if path.suffix.lower() == ".rx" or path.suffix.lower() in {".rxu", ".rx3d", ".robix", ".rxcode", ".cpp", ".c", ".h"}:
            raise FormatError(f"{path.relative_to(directory)}: Robix implementation source must use .rx")


def check_project_manifests(root):
    directory = robix_source_root(root)
    manifests = []
    for path in implementation_files(root):
        if path.suffix == ".rxp":
            load(path)
            manifests.append(path.relative_to(directory).as_posix())
        elif path.suffix.lower() == ".rxp" or (path.suffix == ".rx" and re.match(
                r"(?:\s|//[^\n]*|/\*[\s\S]*?\*/)*(?:Project|Package|Workspace|Toolchain)\s+"
                r"[A-Za-z][A-Za-z0-9_]*\s*\{", path.read_text(encoding="utf-8-sig"))):
            raise FormatError(f"{path.relative_to(directory)}: project and package manifests must use .rxp")
    return manifests


def check_layout(root):
    directory = robix_source_root(root)
    check_source_formats(root)
    manifests = check_project_manifests(root)
    for path in implementation_files(root):
        if path.suffix not in {".rx", ".rxp", ".md"}:
            raise FormatError(f"{path.relative_to(directory)}: store toolchain project metadata in .rxp")
        if not path.resolve().is_relative_to(directory):
            raise FormatError(f"{path.relative_to(directory)}: toolchain file resolves outside Source")
    common = shared_frontend(root)
    ownership = Components.check_package_ownership(root, Packages.catalog(root / "Packages/Builtin"))
    frontend = {root / ownership[f"Robix.Compiler.Frontend.{part}"]["Source"] for part in ("Types", "Translation")}
    if not frontend <= set(common):
        raise FormatError("both Robix-written tools must use the frontend owned by Robix.Compiler")
    project_sources(root, "Runtime")
    return {"Projects": manifests, "SharedSources": [path.relative_to(directory).as_posix() for path in common]}


def project_sources(root, name):
    directory = robix_source_root(root)
    manifest = directory / f"{name}.rxp"
    config = load(manifest)
    if config["Kind"] != "Project" or config["Name"] != name or not config.get("Entry"):
        raise FormatError(f"{manifest}: expected Project {name} with an Entry")
    paths = [(directory / path).resolve() for path in [*config.get("Source", []), config["Entry"]]]
    if any(not path.is_relative_to(directory) for path in paths):
        raise FormatError(f"{manifest}: toolchain project sources must be under Source")
    return paths


def source_bundle(root, name):
    package = robix_source_root(root) / "Shared/Robix/Compiler.rx"
    units = []
    for path in project_sources(root, name):
        source = path.read_bytes()
        if path == package:
            # The bootstrap subset reads a flat unit. The same source can be compiled as a package.
            header, _, source = source.partition(b"\n")
            if not re.fullmatch(rb'Package Robix\.Compiler Version "[0-9]+\.[0-9]+\.[0-9]+" Edition "1";',
                                header.rstrip(b"\r")):
                raise FormatError(f"{path}: expected the Edition 1 Robix.Compiler package header")
        units.append(source)
    return b"\n".join(units)


def shared_frontend(root):
    directory = robix_source_root(root)
    compiler, interpreter = (project_sources(root, name) for name in ("Compiler", "Interpreter"))
    common = compiler[:-1]
    if not common or common != interpreter[:-1]:
        raise FormatError("Compiler and Interpreter must use the same ordered frontend sources")
    allowed = {"Shared", "Runtime", "Tools"}
    if (directory / "Shared/Robix/Compiler.rx" not in common or
            directory / "Shared/Robix/Compiler/Frontend.rx" not in common or
            any(path.relative_to(directory).parts[0] not in allowed for path in common)):
        raise FormatError("toolchain frontend sources must come from Shared, Runtime or Tools")
    shared_names = set().union(*(function_definitions(path) for path in common))
    role_names = set()
    for name, entry in (("Compiler", compiler[-1]), ("Interpreter", interpreter[-1])):
        if not entry.is_relative_to(directory / name):
            raise FormatError(f"{name}.rxp: entry must be under Source/{name}")
        definitions = set().union(*(function_definitions(path) for path in (directory / name).rglob("*.rx")
                                    if "Build" not in path.relative_to(directory).parts
                                    and not path.name.endswith(".test.rx")))
        duplicates = (definitions - {"Main"}) & (shared_names | role_names)
        if duplicates:
            raise FormatError(f"{name} duplicates shared toolchain definitions: {', '.join(sorted(duplicates))}")
        role_names.update(definitions - {"Main"})
    return common


def function_definitions(path):
    text = path.read_text(encoding="utf-8-sig")
    return set(re.findall(r"(?m)^[ \t]*Function[ \t]+([A-Za-z][A-Za-z0-9]*)[ \t]*\(", text))
