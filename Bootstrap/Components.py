"""Validate the development inventory of C++ bootstrap responsibilities."""
import ast
from collections import defaultdict
import json
from pathlib import Path, PurePosixPath
import re

from Formats import FormatError
import Repository


def check_shared_dependencies(root):
    """Check the local include graph rooted at the shared driver units."""
    bootstrap = root / "Bootstrap"
    includes = [bootstrap / path for path in ("Include", "Include/Internal", "Bindings")]
    role_headers = {"CompilerDriver.h", "InterpreterDriver.h", "CompilerNative.h", "Repl.h"}
    visited = set()
    active = set()

    def visit(path):
        if path in active:
            raise FormatError(f"cyclic shared driver include: {path.relative_to(root)}")
        if path in visited:
            return
        active.add(path)
        for name in re.findall(r'(?m)^\s*#\s*include\s+"([^"]+)"', path.read_text(encoding="utf-8-sig")):
            for directory in (path.parent, *includes):
                dependency = (directory / name).resolve()
                if not dependency.is_file():
                    continue
                if (dependency.name in role_headers or any(
                        dependency.is_relative_to(bootstrap / "Source" / role)
                        for role in ("Compiler", "Interpreter"))):
                    raise FormatError(f"shared driver depends on executable implementation: {dependency.relative_to(root)}")
                visit(dependency)
                break
        active.remove(path)
        visited.add(path)

    for unit in Repository.bootstrap_units(root, "DriverShared"):
        visit(unit)


def check_source_files(root):
    for directory in ("Bootstrap/Source", "Bootstrap/Include", "Bootstrap/Bindings",
                      "Bootstrap/Platform", "Bootstrap/Runtime", "Bootstrap/Tests", "Bootstrap/Tools",
                      "Native"):
        for source in (root / directory).rglob("*"):
            if source.suffix not in {".cpp", ".c", ".h", ".py"} or not source.is_file():
                continue
            if "Build" in source.relative_to(root).parts:
                continue
            text = source.read_text(encoding="utf-8-sig")
            if source.suffix == ".py":
                module = ast.parse(text, filename=str(source))
                statements = module.body
                if ast.get_docstring(module, clean=False) is not None:
                    statements = statements[1:]
                present = any(not isinstance(statement, ast.Pass) for statement in statements)
            else:
                body = re.sub(r"//[^\n]*|/\*[\s\S]*?\*/", "", text)
                guard = re.match(r"\s*#\s*ifndef[ \t]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*\n"
                                 r"[ \t]*#\s*define[ \t]+\1[ \t]*\n", body)
                if guard:
                    body = re.sub(r"(?m)^[ \t]*#\s*endif[ \t]*\s*\Z", "", body[guard.end():])
                body = re.sub(r"(?m)^[ \t]*#\s*pragma[ \t]+once[ \t]*$", "", body)
                present = bool(body.strip())
            if not present:
                raise FormatError(f"{source.relative_to(root)}: empty implementation; reserve its component in Components.json")


def declared(source, anchor):
    text = source.read_text(encoding="utf-8-sig")
    if source.suffix == ".py":
        nodes = ast.walk(ast.parse(text, filename=str(source)))
        return any(isinstance(node, (ast.ClassDef, ast.FunctionDef)) and node.name == anchor for node in nodes)
    name = re.escape(anchor)
    return bool(re.search(rf"(?m)^[ \t]*(?:(?:class|struct)[ \t]+{name}[ \t]*[{{:]"
                          rf"|[\w:][\w:<>,&* \t]+[ \t&*](?:\w+::)*{name}[ \t]*\([^;{{]*\)[^;{{]*\{{)", text))


def check_package_ownership(root, packages):
    """Bind internal package responsibilities to their actual reusable code."""
    path = root / "Bootstrap/PackageComponents.json"
    assignments = json.loads(path.read_text(encoding="utf-8"))
    expected = {f"{entry['Name']}.{capability}" for entry in packages
                for capability, status in entry.get("Capabilities", {}).items() if status == "Internal"}
    if not isinstance(assignments, dict) or assignments.keys() != expected:
        raise FormatError("internal built-in capabilities must match the package component assignments")
    used = set()
    entries = (root / "Bootstrap/Source/Compiler", root / "Bootstrap/Source/Interpreter",
               root / "Source/Compiler", root / "Source/Interpreter")
    for capability, assignment in assignments.items():
        if (not isinstance(assignment, dict) or assignment.keys() != {"Source", "Anchor"} or
                not all(isinstance(value, str) for value in assignment.values())):
            raise FormatError(f"{capability}: expected a source path and a named definition")
        relative = assignment["Source"]
        anchor = assignment["Anchor"]
        if (not re.fullmatch(r"(?:Bootstrap|Source|Native)/(?:[A-Za-z][A-Za-z0-9]*/)*[A-Za-z][A-Za-z0-9]*\.(?:c|cpp|h|py|rx)", relative)
                or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", anchor)):
            raise FormatError(f"{capability}: expected a source path and a named definition")
        source = (root / relative).resolve()
        definition = (source, anchor)
        if (not source.is_relative_to(root) or any(source.is_relative_to(directory) for directory in entries) or
                source.stem in {"SeedMain", "Build", "ManagedCommands", "ToolDriver"} or
                not source.is_file() or definition in used or not declared(source, anchor)):
            raise FormatError(f"{capability}: missing, duplicate or executable-owned definition {relative}:{anchor}")
        used.add(definition)
    return assignments


def check(root):
    registry = root / "Bootstrap/Components.json"
    components = json.loads(registry.read_text(encoding="utf-8"))
    if not isinstance(components, dict) or not components:
        raise FormatError("expected named bootstrap components")
    check_source_files(root)
    locations = []
    definitions = set()
    colocated = defaultdict(list)
    for name, component in components.items():
        if not re.fullmatch(r"[A-Z][A-Za-z0-9]*", name) or not isinstance(component, dict):
            raise FormatError(f"invalid bootstrap component {name}")
        if set(component) == {"Reserved"} and isinstance(component["Reserved"], str) and component["Reserved"].strip():
            locations.append({"Component": name, "State": "Reserved", "Reason": component["Reserved"]})
            continue
        if set(component) != {"Source", "Anchor"} or not all(isinstance(field, str) for field in component.values()):
            raise FormatError(f"{name}: expected a source definition or a reservation reason")
        relative = PurePosixPath(component["Source"])
        if (not re.fullmatch(r"(?:Bootstrap|Native)/(?:[A-Za-z][A-Za-z0-9]*/)*[A-Za-z][A-Za-z0-9]*\.(?:h|c|cpp|py)",
                             component["Source"]) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", component["Anchor"])):
            raise FormatError(f"{name}: invalid component source or anchor")
        source = root / Path(relative)
        if not source.is_file() or not source.resolve().is_relative_to(root.resolve()) or not declared(source, component["Anchor"]):
            raise FormatError(f"{name}: missing definition {component['Anchor']} in {relative}")
        definition = (source.resolve(), component["Anchor"])
        if definition in definitions:
            raise FormatError(f"{name}: duplicate component definition {component['Anchor']} in {relative}")
        definitions.add(definition)
        colocated[relative.parent].append(name)
        locations.append({"Component": name, "State": "Mapped", **component})
    for component in locations:
        if component["State"] == "Mapped":
            namespace = PurePosixPath(component["Source"]).parent
            component["Directory"] = namespace.as_posix()
            component["SharesDirectoryWith"] = [peer for peer in colocated[namespace] if peer != component["Component"]]
    return locations
