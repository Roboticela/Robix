"""Validate the allowed dependencies between built-in package domains."""
from Formats import DEFERRED_FRONTENDS, FormatError


LAYERS = {
    "Foundation": {"Foundation"},
    "Tooling": {"Foundation", "Tooling"},
    "Native": {"Foundation", "Native"},
    "Domain": {"Foundation", "Native", "Domain"},
}
RUNTIMES = {"Hosted", "Freestanding"}


def check_execution(entry):
    name = entry["Name"]
    modes = entry.get("Execution")
    libraries = entry.get("PlatformLibraries")
    if (not isinstance(modes, dict) or modes.keys() != RUNTIMES or
            any(mode not in ("Supported", "Reserved", "Unavailable") for mode in modes.values()) or
            (entry["Status"] != "Available" and "Supported" in modes.values())):
        raise FormatError(f"{name}: define hosted and freestanding availability without advertising reserved services")
    if (not isinstance(libraries, dict) or libraries.keys() != RUNTIMES or
            any(value not in ("None", "Optional", "Required") for value in libraries.values()) or
            libraries["Freestanding"] != "None" or any(
                modes[runtime] == "Unavailable" and libraries[runtime] != "None" for runtime in RUNTIMES)):
        raise FormatError(f"{name}: platform library requirements conflict with runtime availability")


def check_layers(entries, *, require_ownership=False):
    packages = {entry["Name"]: entry for entry in entries}
    graph = {}
    for name, entry in packages.items():
        capabilities = entry.get("Capabilities", {})
        frontends = entry.get("RequiresFrontend", {})
        if (not isinstance(frontends, dict) or any(
                capabilities.get(capability) != "Deferred" or suffix not in DEFERRED_FRONTENDS
                for capability, suffix in frontends.items())):
            raise FormatError(f"{name}: reserved frontends may only be required by deferred capabilities")
        if entry["Status"] == "Deferred" and (entry.get("Directory") or not capabilities or
                                              set(capabilities.values()) != {"Deferred"}):
            raise FormatError(f"{name}: a deferred package cannot have a directory or active capabilities")
        if "Layer" not in entry:
            if require_ownership:
                raise FormatError(f"{name}: built-in packages require a layer and owner")
            continue
        layer = entry["Layer"]
        dependencies = entry.get("AllowedDependencies")
        if (not entry.get("Owner") or not isinstance(layer, str) or layer not in LAYERS or
                not isinstance(dependencies, list) or
                any(not isinstance(item, str) or item not in packages for item in dependencies) or
                len(dependencies) != len(set(dependencies))):
            raise FormatError(f"{name}: invalid built-in layer or dependency declarations")
        if layer == "Domain" and entry.get("Directory") and "Internal" not in capabilities.values():
            raise FormatError(f"{name}: create a domain directory when implementation begins")
        if layer == "Native":
            check_execution(entry)
        if name == "Robix.Core" and (layer != "Foundation" or dependencies):
            raise FormatError("Robix.Core must remain a dependency-free foundation package")
        graph[name] = dependencies

    active = []
    visited = set()

    def visit(name):
        if name in active:
            cycle = active[active.index(name):] + [name]
            raise FormatError("cyclic built-in package dependency: " + " -> ".join(cycle))
        if name in visited:
            return
        active.append(name)
        layer = packages[name]["Layer"]
        allowed = {"Foundation"} if name == "Robix.Compiler" else LAYERS[layer]
        for dependency in graph[name]:
            if packages[dependency].get("Layer") not in allowed:
                raise FormatError(f"{name}: dependency on {dependency} crosses its package layer")
            visit(dependency)
        active.pop()
        visited.add(name)

    for name in graph:
        visit(name)
    return graph


def check_imports(name, dependencies, graph, *, namespaces=False):
    allowed = graph.get(name, [])
    for dependency in sorted(dependencies):
        # The longest registered package name owns syntax and selective imports.
        candidates = (package for package in graph if dependency == package or dependency.startswith(package + "."))
        owner = max(candidates, key=len, default=dependency) if namespaces else dependency
        if owner not in allowed:
            raise FormatError(f"{name}: {dependency} is outside the declared built-in dependency boundary")
