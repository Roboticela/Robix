"""Manifest build graph, locked package inputs and disposable incremental state."""
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from contextlib import contextmanager
from dataclasses import asdict, dataclass, field
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from Formats import FormatError, Parser, load, native_artifacts, project_files, project_sources, within
from PackageStore import ASSET_LIMIT, Store, bounded_file, official_bundle, recorded_pins, requirements
import Cache
import Layout
import Release
import Targets
import Trust


def inside(root, relative, description):
    return within(root, relative, description)


def manifest_for(source, validate_tests=True):
    if source.suffix == ".rxp":
        return source.resolve()
    source = source.resolve()
    for directory in source.parents:
        matches = []
        for candidate in sorted(directory.glob("*.rxp")):
            config = Parser(candidate).manifest()
            entries = [config.get("Entry"), *config.get("Source", []), *config.get("Test", []), *config.get("MemoryCheck", [])]
            entries.extend(artifact.get("Entry") for artifact in config.get("Artifact", {}).values())
            entries.extend(override.get("Entry") for artifact in config.get("Artifact", {}).values()
                           for override in artifact.get("Target", {}).values())
            role = "Test" if source.name.endswith(".test.rx") else "Source"
            if (any(entry and (directory / entry).resolve() == source for entry in entries) or
                    any(source.is_relative_to(directory / folder) for folder in config.get(role + "Directory", ())) and
                    source in project_files(directory, config, role)):
                if validate_tests:
                    load(candidate)
                matches.append(candidate)
        if len(matches) > 1:
            raise FormatError(f"{source}: more than one .rxp declares this source")
        if matches:
            return matches[0]
    return None


def platform_settings(manifest, config, target, llvm, *, host=None):
    effective = {**config, **Targets.override(config.get("Target", {}), target)}
    inherited = {}
    if effective.get("ToolchainFile"):
        path = (manifest.parent / effective["ToolchainFile"]).resolve()
        toolchain = load(path)
        host = host or target
        if not Targets.same(toolchain.get("HostTarget", host), host):
            raise FormatError(f"{manifest}: toolchain requires host target {toolchain['HostTarget']}")
        if not Targets.same(toolchain.get("TargetTriple", target), target):
            raise FormatError(f"{manifest}: toolchain targets {toolchain['TargetTriple']}, selected {target}")
        if toolchain.get("LLVMVersion", llvm) != llvm:
            raise FormatError(f"{manifest}: toolchain requires LLVM {toolchain['LLVMVersion']}, found {llvm}")
        for key in ("LanguageEdition", "RuntimeAbi", "BootstrapAbi", "ManifestSchema", "PackageVersionScheme"):
            supported = Release.METADATA[key]
            if toolchain.get(key, supported) != supported:
                raise FormatError(f"{manifest}: toolchain requires {key} {toolchain[key]}, found {supported}")
        inherited.update({key: value for key, value in toolchain.items()
                          if key not in {"Kind", "Name", "HostTarget", "TargetTriple", "LLVMVersion", *Release.FIELDS}})
        for key in ("Sdk", "Sysroot", "LinkerScript"):
            if key in inherited:
                inherited[key] = str(path.parent / inherited[key])
        if "Linker" in inherited and (path.parent / inherited["Linker"]).is_file():
            inherited["Linker"] = str(path.parent / inherited["Linker"])
        if "LibraryDirectory" in inherited:
            inherited["LibraryDirectory"] = [str(path.parent / folder) for folder in inherited["LibraryDirectory"]]
    return {**inherited, **effective}


def runtime(settings, freestanding=False, allocator=None):
    bedrock = settings.get("Category") == "Bedrock"
    configured = settings.get("Runtime")
    freestanding = freestanding or settings.get("Freestanding") == "True" or configured == "Freestanding" or bedrock
    if configured == "Hosted" and freestanding:
        raise FormatError("Hosted Runtime conflicts with Bedrock or Freestanding")
    allocator = allocator or settings.get("Allocator") or ("None" if bedrock else None)
    if freestanding and allocator == "System":
        raise FormatError("System Allocator requires a Hosted Runtime")
    return freestanding, allocator


def required_packages(manifest, config, target, installed, builtin):
    direct = requirements(config, target)
    pins = recorded_pins(config, target)
    if not direct and not pins:
        return {}
    if not pins:
        raise FormatError(f"{manifest}: run restore to resolve dependencies for {target}")
    return Store(installed, builtin, manifest, config).resolve(direct, target, pins, locked=True)


def stage_packages(selected, work, build_dir):
    if not selected:
        return None
    root = work / "Packages"
    root.mkdir(exist_ok=True)
    for name, (candidate, alias) in selected.items():
        relative = Path(*name.split(".")).with_suffix(".rx")
        if alias == "Official":
            if official_bundle(Layout.builtin(build_dir), name).integrity != candidate.integrity:
                raise FormatError(f"bundled compiler package {name} differs from the locked official source")
            continue
        output = inside(root, relative, "staged package")
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(candidate.source)
    return root


def native_inputs(manifest, config, selected, target):
    def local_asset(name):
        candidate = manifest.parent / name
        resolved = within(manifest.parent, name, "NativeArtifact")
        if candidate.is_symlink() or not resolved.is_file():
            raise FormatError(f"Native006: {manifest.name} does not own native artifact {name}")
        return bounded_file(resolved, ASSET_LIMIT)

    sources = [(config.get("Name", manifest.stem), config, local_asset)]
    for candidate, _ in selected.values():
        sources.append((f"{candidate.name} {candidate.version}", candidate.config, dict(candidate.assets).__getitem__))
    return [({**artifact, "Owner": owner}, read(artifact["File"])) for owner, package, read in sources
            for artifact in native_artifacts(package) if artifact["TargetName"] == target.name]


def stage_native_inputs(work, output, inputs, windows, verify_role):
    links = []
    runtime = []
    names = {}
    owned_loaders = {}
    if windows:
        for artifact, _ in inputs:
            if artifact["Role"] == "Shared":
                owned_loaders.setdefault(artifact["Owner"], set()).add(
                    artifact.get("LoaderName", artifact["File"]).casefold())
    for artifact, data in inputs:
        role = artifact["Role"]
        name = artifact.get("LoaderName", artifact["File"])
        key = name.casefold() if windows else name
        if key in names:
            prior_role, prior_data, prior_owner = names[key]
            if (prior_role, prior_data) != (role, data):
                raise FormatError(f"Native006: {name} is provided by both {prior_owner} and {artifact['Owner']}")
            continue
        names[key] = role, data, artifact["Owner"]
        directory = work / "PackageNative"
        directory.mkdir(exist_ok=True)
        staged = directory / name
        staged.write_bytes(data)
        verify_role(staged, artifact)
        if windows and role == "Import" and artifact["Owner"] in owned_loaders:
            required = Targets.windows_import_loaders(staged)
            if not required or not required <= owned_loaders[artifact["Owner"]]:
                raise FormatError(f"Native006: {name} imports a DLL outside the declared payloads of {artifact['Owner']}")
        if role == "Shared":
            destination = output.with_name(name)
            if (destination == output or destination.is_symlink() or
                    (destination.exists() and (not destination.is_file() or bounded_file(destination, ASSET_LIMIT) != data))):
                raise FormatError(f"package library would overwrite {destination}")
            runtime.append((staged, destination))
        if role != "Shared" or not windows:
            links.append(staged)
    return links, runtime


def file_hash(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def atomic_copy(source, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        stage = Path(temp) / destination.name
        shutil.copy2(source, stage)
        os.replace(stage, destination)


def atomic_json(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as temp:
        stage = Path(temp) / path.name
        stage.write_text(json.dumps(obj, sort_keys=True) + "\n", encoding="utf-8")
        os.replace(stage, path)


@contextmanager
def build_guard(directory):
    guard = inside(directory, Path("Cache") / "ActiveBuild", "build guard")
    guard.parent.mkdir(parents=True, exist_ok=True)
    try:
        guard.mkdir()
    except FileExistsError as error:
        raise FormatError(f"a build already owns {directory}") from error
    try:
        yield
    finally:
        guard.rmdir()


def fingerprint(settings, sources):
    stable = []
    for source in dict.fromkeys(sources):
        if not source.is_file():
            raise FormatError(f"missing declared build input {source}")
        stable.append((source.as_posix(), file_hash(source)))
    decoded = json.dumps([Cache.VERSION, settings, stable], sort_keys=True, default=str)
    return hashlib.sha256(decoded.encode()).hexdigest()


def compiler_inputs(build_dir, include_packages=True):
    names = ["Seed", "Robix", "Robixc", "EmitObject"]
    binaries = [Layout.tool(build_dir, name) for name in names]
    runtime = [Layout.support(build_dir, name) for name in ("Host.o", *Layout.RUNTIME_IR)]
    stdlib = sorted(path for path in Layout.builtin(build_dir).rglob("*")
                    if path.is_file() and path.suffix in {".rx", ".rxp", ".json"}) if include_packages else ()
    tools = [Path(found) for name in ("clang", "opt", "llc", "llvm-link", "llvm-ar", "llvm-as", "llvm-objcopy",
                                     "llvm-config", "lld-link", "ld.lld", "lli")
             if (found := shutil.which(name))]
    # Changes to orchestration can be as significant as changes to generated IR.
    scripts = sorted(Path(__file__).resolve().parent.glob("*.py"))
    return {path.as_posix(): file_hash(path) for path in (*binaries, *runtime, *stdlib, *tools, *scripts)}


def extension_inputs(root, settings):
    return [inside(root, path, role) for role in ("SyntaxExtension", "CompilerExtension") for path in settings.get(role, ())]


@dataclass
class Job:
    name: str
    kind: str
    config: dict
    output: Path
    needs: set = field(default_factory=set)


EMIT = {"Executable": "executable", "Object": "object", "Static": "static",
        "Shared": "shared", "Assembly": "assembly", "Raw": "raw", "Image": "image", "IR": "ir", "Bitcode": "bitcode"}


def suffix(emit):
    return {"executable": ".exe" if os.name == "nt" else "",
            "object": ".obj" if os.name == "nt" else ".o", "static": ".lib" if os.name == "nt" else ".a",
            "assembly": ".s", "raw": ".bin",
            "image": ".img", "ir": ".ll", "bitcode": ".bc",
            "shared": ".dll" if os.name == "nt" else ".dylib" if os.sys.platform == "darwin" else ".so"}[emit]


class Project:
    def __init__(self, manifest, build_dir, target, llvm, installed, builtin, profile=None, toolchain=None,
                 requested_target=None):
        self.manifest = manifest.resolve()
        self.root = self.manifest.parent
        self.directory = self.root / "Build"
        Layout.allow_output(build_dir, self.directory)
        if self.directory.resolve() != self.directory:
            raise FormatError("project Build directory cannot be a link")
        self.config = load(self.manifest)
        if self.config["Kind"] not in {"Project", "Package"}:
            raise FormatError("select a Project or Package manifest to build")
        if self.config.get("TemplateStatus") == "Reserved":
            raise FormatError(f"{self.manifest}: reserved Bedrock scaffold requires platform configuration before building")
        requested = requested_target or self.config.get("DefaultTarget")
        selected = {**self.config, **Targets.override(self.config.get("Target", {}), requested or target)}
        self.native_target = Targets.compilation_target(target, requested, freestanding=runtime(selected)[0])
        inherited = {"ToolchainFile": toolchain} if toolchain else {}
        self.settings = platform_settings(self.manifest, {**inherited, **self.config},
                                          self.native_target.triple, llvm, host=target)
        self.toolchain = (self.root / self.settings["ToolchainFile"]).resolve() if "ToolchainFile" in self.settings else None
        self.target = self.native_target.triple
        self.llvm = llvm
        self.profile = profile
        self.build_dir = build_dir
        self.selected = required_packages(self.manifest, self.config, self.target, installed, builtin)
        self.identity = None
        self.invocation = {}
        self.jobs = self.plan()

    def plan(self):
        jobs = {}
        occupied = {}
        artifacts = self.config.get("Artifact", {})
        if not artifacts and self.config.get("Entry"):
            kind = "Static" if self.config["Kind"] == "Package" else "Executable"
            artifacts = {self.config["Name"]: {"Entry": self.config["Entry"], "Emit": kind}}
        for kind, group in (("Task", self.config.get("Task", {})), ("Artifact", artifacts)):
            for name, base in sorted(group.items()):
                config = {**base, **Targets.override(base.get("Target", {}), self.target)}
                if config.get("ForTarget") and not any(Targets.same(self.target, target) for target in config["ForTarget"]):
                    continue
                if name in jobs:
                    raise FormatError(f"duplicate build job {name}")
                if kind == "Artifact":
                    conditions = config.get("ForProcessorFeature", ())
                    if conditions:
                        settings = {**self.settings, **config}
                        model = Targets.PROCESSOR_MODELS[self.native_target.architecture]
                        if not set(conditions) <= {*model.baseline_features, *model.optional_features}:
                            raise FormatError(f"Target004: unsupported processor condition in Artifact {name}")
                        selection = Targets.processor_selection(self.native_target, settings.get("Cpu", "Generic"),
                                                                settings.get("ProcessorFeatures", ""))
                        if not set(conditions) <= set(selection["EnabledFeatures"]):
                            continue
                    if config.get("Emit", "Executable") not in EMIT or "Entry" not in config:
                        raise FormatError(f"Artifact {name} requires Entry and a supported Emit")
                    config.setdefault("Emit", "Executable")
                    if config.get("LinkArtifact") and config["Emit"] not in {"Executable", "Shared", "Raw", "Image"}:
                        raise FormatError(f"Artifact {name}: linking requires Executable, Shared or Raw")
                elif not config.get("Command") or not config.get("Output"):
                    raise FormatError(f"Task {name} requires Command and Output")
                if "Output" in config:
                    output = inside(self.directory, config["Output"], f"{name} output")
                else:
                    emit = EMIT[config["Emit"]]
                    selected = {**self.settings, **config}
                    area = self.output_area(selected)
                    freestanding, _ = runtime(selected)
                    suffix = Targets.artifact_suffix(emit, self.native_target, freestanding=freestanding)
                    filename = name + suffix
                    output = Layout.artifact_output(area, emit, filename)
                if output == self.directory or any(
                        parent in output.parents or output in parent.parents or output == parent for parent in occupied):
                    raise FormatError(f"overlapping build output for {name}")
                if output.relative_to(self.directory).parts[0].casefold() == "cache":
                    raise FormatError("Build/Cache is reserved for incremental data")
                occupied[output] = name
                jobs[name] = Job(name, kind, config, output, set(config.get("DependsOn", [])))
        for job in jobs.values():
            sources = self.sources(job)
            if job.kind == "Artifact" and job.config["Emit"] in {"Executable", "Shared", "Raw", "Image"}:
                settings = {**self.settings, **job.config}
                sources.extend(inside(self.root, name, field) for field in ("StartupObject", "StartupAssembly", "WholeArchive")
                               for name in settings.get(field, ()))
            job.needs.update(occupied[path] for path in sources if path in occupied)
            for linked in job.config.get("LinkArtifact", []):
                if linked not in jobs or jobs[linked].kind != "Artifact" or jobs[linked].config["Emit"] not in {"Static", "Object", "Shared"}:
                    raise FormatError(f"{job.name}: LinkArtifact requires an active native library or object artifact")
                consumer = {**self.settings, **job.config}
                provider = {**self.settings, **jobs[linked].config}
                requested = Targets.processor_selection(self.native_target, consumer.get("Cpu", "Generic"),
                                                       consumer.get("ProcessorFeatures", ""))
                required = Targets.processor_selection(self.native_target, provider.get("Cpu", "Generic"),
                                                      provider.get("ProcessorFeatures", ""))
                if (required["Cpu"] not in {"Generic", requested["Cpu"]} or
                        not set(required["RequiredFeatures"]) <= set(requested["EnabledFeatures"])):
                    raise FormatError(f"Target004: {job.name} does not satisfy {linked}'s processor requirements")
                job.needs.add(linked)
            for dependency in job.needs:
                if dependency not in jobs:
                    raise FormatError(f"{job.name} requires inactive or unknown job {dependency}")
        validate_graph({name: job.needs for name, job in jobs.items()})
        return jobs

    def output_area(self, settings):
        profile = self.profile or settings.get("NativeProfile", "Development")
        return Layout.build_area(self.root, self.config["Name"], self.native_target.name, profile)

    def sources(self, job):
        if job.kind == "Task":
            return [inside(self.root, path, "Task Input") for path in job.config.get("Input", [])]
        result = [inside(self.root, job.config["Entry"], "Artifact Entry")]
        defaults = self.settings.get("LinkObject", []) if job.config["Emit"] in {"Executable", "Shared", "Raw", "Image"} else []
        result += [inside(self.root, path, "LinkObject")
                   for path in defaults + job.config.get("LinkObject", [])]
        return result

    def link_order(self, job):
        # Libraries that refer to other libraries must precede them for the native linker.
        seen = set()
        result = []
        def visit(name):
            if name in seen:
                return
            seen.add(name)
            for linked in reversed(self.jobs[name].config.get("LinkArtifact", [])):
                visit(linked)
            result.append(name)

        for name in reversed(job.config.get("LinkArtifact", [])):
            visit(name)
        return [self.jobs[name].output for name in reversed(result)]

    def linked_shared_inputs(self, links):
        shared = {job.output for job in self.jobs.values() if job.kind == "Artifact" and job.config["Emit"] == "Shared"}
        for path in links:
            if path not in shared:
                continue
            record = {"File": path.name, "LoaderName": path.name, "Role": "Shared",
                      "Owner": f"project artifact {path.name}"}
            yield path, record
            if self.native_target.system == "Windows":
                stub = path.with_name(path.stem + ".Import.lib")
                yield stub, {"File": stub.name, "Role": "Import", "Owner": record["Owner"]}

    def cached(self, name, inputs, settings, no_cache, action, output=None, verify=None):
        if self.identity is None:
            raise RuntimeError("prepare the project before scheduling jobs")
        package_ids = {name: item[0].integrity for name, item in self.selected.items()}
        base_inputs = [self.manifest] + ([self.toolchain] if self.toolchain else [])
        key = fingerprint([asdict(self.native_target), self.target, self.llvm, self.profile, self.identity,
                           package_ids, settings, self.invocation, str(output),
                           os.environ.get("PATH")],
                          [*base_inputs, *inputs])
        profile = self.profile or settings.get("NativeProfile", self.settings.get("NativeProfile", "Development"))
        emit = settings.get("Emit")
        category = "Tasks" if emit is None else "Linking" if emit in {"Executable", "Shared", "Raw", "Image"} else "Objects"
        stamp = inside(self.directory, Cache.location(category, self.config["Name"], self.native_target.name, profile,
                       name + ".json"), "incremental cache")
        saved = Cache.read(stamp, key) if not no_cache else None
        if saved is not None and output is not None and output.is_file() and not output.is_symlink():
            if saved.get("Output") == file_hash(output):
                if verify:
                    verify()
                return "Cached"
        status = action()
        if status:
            return status
        atomic_json(stamp, Cache.receipt(key, {"Output": file_hash(output) if output else None}))
        return "Built"

    def local_inputs(self, source):
        if self.selected:
            return []
        directory = source.parent / "Packages"
        return sorted(path for path in directory.rglob("*.rx") if path.is_file() and
                      not path.relative_to(directory).parts[0] in {"Installed", "Builtin"}) if directory.is_dir() else []

    def authorize_build(self, allowed):
        if self.manifest in allowed:
            return
        tasks = sorted(job.name for job in self.jobs.values() if job.kind == "Task")
        native_tools = any(settings.get("Linker") or settings.get("LinkArgument") or settings.get("StartupAssembly") for settings in
                           [self.settings, *(job.config for job in self.jobs.values() if job.kind == "Artifact")])
        if tasks or native_tools:
            purpose = ", ".join([*tasks, *(["custom linker settings"] if native_tools else [])])
            raise FormatError(f"{self.manifest}: build requires --TrustBuild for {purpose}")

    def run_job(self, job, work, package_root, no_cache, compile_native, verify_native):
        inputs = self.sources(job) + [self.jobs[name].output for name in sorted(job.needs)]
        if job.kind == "Task":
            command = job.config["Command"]
            tool = shutil.which(command, path=os.environ.get("PATH")) if not Path(command).parent.parts else None
            if tool is None:
                tool = Path(command) if Path(command).is_absolute() else inside(self.root, command, "Task Command")
                if not tool.is_file():
                    raise FormatError(f"Task {job.name}: command not found")
            tool_input = Path(tool)
            if os.name == "nt" and Path(tool).name.casefold() in {"python.exe", "python3.exe"} and (
                    "WindowsApps" in Path(tool).parts and Path(tool).stat().st_size == 0):
                # The Store command alias is an execution stub rather than a readable file.
                tool_input = Path(sys.base_prefix) / "python.exe"
            inputs.append(tool_input.resolve())

            def execute_task():
                with tempfile.TemporaryDirectory(dir=work) as temporary:
                    output = Path(temporary) / job.output.name
                    args = [str(output) if item == "{Output}" else item for item in job.config.get("Argument", [])]
                    protected = Trust.protected_environment(self.config)
                    environment = {key: value for key, value in os.environ.items() if key not in protected}
                    environment["ROBIX_TASK_OUTPUT"] = str(output)
                    result = subprocess.run([tool, *args], cwd=self.root, env=environment, capture_output=True)
                    for stream, data in ((sys.stdout, result.stdout), (sys.stderr, result.stderr)):
                        if data:
                            print(Trust.redact(data.decode("utf-8", errors="replace"), self.config), file=stream, end="")
                    if result.returncode:
                        raise FormatError(f"Task {job.name} failed with exit status {result.returncode}")
                    if not output.is_file() or output.is_symlink():
                        raise FormatError(f"Task {job.name} did not produce its declared output")
                    atomic_copy(output, job.output)

            return self.cached("Task-" + job.name, inputs, job.config, no_cache, execute_task, job.output)
        source = inputs[0]
        inputs.extend(project_sources(self.root, self.settings, source))
        inputs.extend(self.local_inputs(source))
        if self.config["Kind"] == "Package":
            # Source directives can add sibling files to the package entry.
            inputs.extend(sorted(path for path in source.parent.glob("*.rx")
                                 if path != source and path.is_file() and not path.is_symlink() and
                                 not path.name.endswith(".test.rx")))
            inputs.extend(self.root / artifact["File"] for artifact in native_artifacts(self.config))
        settings = {**self.settings, **job.config}
        inputs.extend(extension_inputs(self.root, settings))
        if job.config["Emit"] in {"Executable", "Shared", "Raw", "Image"}:
            directories = Targets.library_search_paths(
                (source.parent, *(self.root / name for name in settings.get("LibraryDirectory", ()))), self.native_target)
            inputs.extend(path for directory in directories for path in sorted(directory.iterdir())
                          if path.suffix.lower() in {".lib", ".a"} and path.is_file() and not path.is_symlink())
        if settings.get("LinkerScript"):
            inputs.append((self.root / settings["LinkerScript"]).resolve())
        if job.config["Emit"] in {"Executable", "Shared", "Raw", "Image"}:
            for field in ("StartupObject", "StartupAssembly", "WholeArchive"):
                inputs.extend(inside(self.root, name, field) for name in settings.get(field, ()))
        if settings.get("Linker"):
            local = self.root / settings["Linker"]
            tool = local if local.is_file() else shutil.which(settings["Linker"])
            if tool:
                inputs.append(Path(tool).resolve())
        links = self.link_order(job)
        linked_shared = list(self.linked_shared_inputs(links))
        inputs.extend(path for path, _ in linked_shared)
        if job.config["Emit"] == "Shared" and self.native_target.system == "Windows":
            stub = job.output.with_name(job.output.stem + ".Import.lib")
            no_cache = no_cache or not stub.is_file() or stub.is_symlink()
        if job.config["Emit"] in {"Executable", "Shared"}:
            for artifact, data in [*native_inputs(self.manifest, self.config, self.selected, self.native_target),
                                   *((record, bounded_file(path, ASSET_LIMIT)) for path, record in linked_shared)]:
                if artifact["Role"] == "Shared":
                    library = job.output.with_name(artifact.get("LoaderName", artifact["File"]))
                    no_cache = no_cache or not library.is_file() or library.is_symlink() or bounded_file(library, ASSET_LIMIT) != data

        def execute_artifact():
            job.output.parent.mkdir(parents=True, exist_ok=True)
            compile_native(self, job, source, links, package_root)

        return self.cached("Artifact-" + job.name, [*inputs, *links], settings,
                           no_cache, execute_artifact, job.output,
                           lambda: verify_native(self, job, source, links, package_root))

    def task_dependencies(self, task):
        if task not in self.jobs or self.jobs[task].kind != "Task":
            raise FormatError(f"{self.manifest}: unknown custom task {task}")
        selected = {task}
        pending = [task]
        while pending:
            job = self.jobs[pending.pop()]
            if job.kind != "Task":
                raise FormatError(f"Task {task} depends on an artifact; run the managed build to verify it")
            new = job.needs - selected
            selected.update(new)
            pending.extend(new)
        return selected

    def build(self, jobs, no_cache, compile_native, before_artifacts=None, test_inputs=(), *, task=None, verify_native=None):
        if not self.jobs:
            if task is not None:
                self.task_dependencies(task)
            return {}
        selected = self.jobs.keys() if task is None else self.task_dependencies(task)
        self.identity = compiler_inputs(self.build_dir)
        with build_guard(self.directory), tempfile.TemporaryDirectory() as scratch:
            work = Path(scratch)
            package_root = stage_packages(self.selected, work, self.build_dir)
            graph = {name: self.jobs[name].needs for name in selected}
            def run(name):
                return self.run_job(self.jobs[name], work, package_root, no_cache or verify_native is None and task is None,
                                    compile_native, verify_native)
            if before_artifacts is None:
                return schedule(graph, jobs, run)
            setup = {name for name, job in self.jobs.items() if job.output in test_inputs}
            pending = list(setup)
            while pending:
                name = pending.pop()
                if self.jobs[name].kind != "Task":
                    raise FormatError("pre-build tests require generated source, not an untested native artifact")
                missing = graph[name] - setup
                setup.update(missing)
                pending.extend(missing)
            outcomes = schedule({name: graph[name] for name in setup}, jobs, run)
            before_artifacts()
            outcomes.update(schedule({name: needs - setup for name, needs in graph.items() if name not in setup}, jobs, run))
            return outcomes

def validate_graph(graph):
    remaining = {name: set(dependencies) for name, dependencies in graph.items()}
    while remaining:
        ready = {name for name, dependencies in remaining.items() if not dependencies}
        if not ready:
            raise FormatError("cyclic build dependencies: " + ", ".join(sorted(remaining)))
        remaining = {name: dependencies - ready for name, dependencies in remaining.items() if name not in ready}


def schedule(graph, jobs, action):
    if jobs < 1:
        raise FormatError("Jobs must be positive")
    pending = {name: set(dependencies) for name, dependencies in graph.items()}
    completed = {}
    running = {}
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        while pending or running:
            ready = sorted(name for name, dependencies in pending.items() if dependencies <= completed.keys())
            for name in ready[:jobs - len(running)]:
                running[pool.submit(action, name)] = name
                del pending[name]
            if not running:
                raise FormatError("cyclic or missing build dependency")
            done, _ = wait(running, return_when=FIRST_COMPLETED)
            for future in sorted(done, key=running.__getitem__):
                name = running.pop(future)
                completed[name] = future.result()
    return {name: completed[name] for name in sorted(completed)}
