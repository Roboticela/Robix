"""Selective, verified .test.rx execution and dependency-keyed test results."""
from dataclasses import asdict, dataclass, field
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import tempfile
import time
from collections import Counter

from Formats import FormatError, Parser, checked_names, discovery_error, load, project_files, project_sources, source_role
from PackageStore import Store, official_bundle, package_location, recorded_pins, requirements
import Project
import Encoding
import Layout
import Cache
import Trust

KINDS = ("Unit", "Memory", "Performance", "Regression", "Conformance")
NAME = r"[A-Za-z_][A-Za-z_0-9]*(?:\.[A-Za-z_][A-Za-z_0-9]*)*"
STRING = r'"(?:[^"\\\x00-\x1f]|\\.)*"'
ASSOCIATION = re.compile(rf"({STRING})(?:\s+(Function|Method|Class)\s+({NAME}))?\s*\Z")
EXCLUDED = {"build", "packages"}
DIAGNOSTIC_LEVELS = ("Fatal", "Error", "Warning", "Note", "Suggestion", "Information")
DIAGNOSTIC_RECORD = re.compile(rf'^RobixDiagnostic ([0-5]) {STRING} "([A-Za-z0-9_.-]+)" ')


def exe(build, name):
    return Layout.tool(build, name)


@dataclass
class Case:
    path: Path
    subject: Path | None = None
    declarations: list = field(default_factory=list)
    kind: str = "Unit"
    target: str | None = None
    skip: str | None = None
    budget: int | None = None
    limit: int | None = None
    error: str | None = None
    static: bool = False
    diagnostics: list[tuple[str, str]] = field(default_factory=list)
    no_leaks: bool = False
    heap_bytes: int | None = None
    allocations: int | None = None


@dataclass
class Result:
    path: str
    verification: str
    execution: str
    status: int = 0
    elapsed_ms: int | None = None
    details: str = ""
    verification_cached: bool = False


def read_case(path):
    case = Case(path.resolve())
    try:
        directives = set()
        for number, line in enumerate(Encoding.decode(path.read_bytes(), path).split("\n"), 1):
            line = line.strip(" \t\r")
            if not line:
                continue
            if not line.startswith("//"):
                break
            words = line[2:].strip().split(maxsplit=1)
            if not words:
                continue
            setting = words[0]
            if setting not in {"TestFor", "TestKind", "TestTarget", "TestBudget", "TestLimit", "TestSkip",
                               "TestDiagnostic", "TestNoLeaks", "TestHeapBytes", "TestAllocations"}:
                continue
            value = words[1] if len(words) == 2 else ""
            if setting not in {"TestFor", "TestDiagnostic"} and setting in directives:
                raise FormatError(f"{path}:{number}: duplicate {setting}")
            directives.add(setting)
            if setting == "TestFor":
                match = ASSOCIATION.fullmatch(value)
                if not match:
                    raise FormatError(f"{path}:{number}: invalid TestFor association")
                source, kind, declaration = match.groups()
                subject = (path.parent / json.loads(source)).resolve()
                if source_role(subject) != "Source" or (case.subject and case.subject != subject):
                    raise FormatError(f"{path}:{number}: a suite can associate with one ordinary .rx source")
                if kind == "Method" and "." not in declaration:
                    raise FormatError(f"{path}:{number}: a method association needs Class.Method")
                case.subject = subject
                if kind and (kind, declaration) not in case.declarations:
                    case.declarations.append((kind, declaration))
            elif setting == "TestKind":
                if value not in KINDS:
                    raise FormatError(f"{path}:{number}: unknown TestKind")
                case.kind = value
            elif setting == "TestDiagnostic":
                parts = value.split()
                if len(parts) != 2 or parts[0] not in DIAGNOSTIC_LEVELS or not re.fullmatch(r"[A-Za-z0-9_.-]+", parts[1]):
                    raise FormatError(f"{path}:{number}: TestDiagnostic requires a severity and diagnostic code")
                case.diagnostics.append((parts[0], parts[1]))
            elif setting == "TestNoLeaks":
                if value:
                    raise FormatError(f"{path}:{number}: TestNoLeaks takes no arguments")
                case.no_leaks = True
            elif setting in {"TestTarget", "TestSkip"}:
                if not re.fullmatch(STRING, value):
                    raise FormatError(f"{path}:{number}: expected a quoted {setting} value")
                setattr(case, "target" if setting == "TestTarget" else "skip", json.loads(value))
            else:
                if not re.fullmatch(r"[1-9][0-9]{0,8}", value):
                    raise FormatError(f"{path}:{number}: {setting} requires a positive integer")
                property_name = {"TestBudget": "budget", "TestLimit": "limit",
                                 "TestHeapBytes": "heap_bytes", "TestAllocations": "allocations"}[setting]
                setattr(case, property_name, int(value))
        if case.subject is None:
            sibling = path.with_name(path.name.removesuffix(".test.rx") + ".rx")
            if sibling.is_file():
                case.subject = sibling.resolve()
    except (OSError, ValueError) as failure:
        case.error = str(failure)
    return case


def directory_tests(directory):
    for root, dirs, files in os.walk(directory, onerror=discovery_error):
        checked_names(root, dirs + files)
        dirs[:] = sorted(child for child in dirs if not child.startswith(".") and child.casefold() not in EXCLUDED and
                         not (Path(root) / child).is_symlink() and
                         (Path(root) / child).resolve() == Path(root) / child)
        for name in sorted(files):
            path = Path(root) / name
            if not name.startswith(".") and name.endswith(".test.rx") and not path.is_symlink() and path.is_file():
                yield path


def owning_manifest(source):
    return Project.manifest_for(source, validate_tests=False)


def project_cases(manifest, inherited=None):
    # Discover explicit test entries without reading or running any workspace member's dependencies.
    config = Parser(manifest).manifest()
    if config["Kind"] == "Workspace":
        toolchain = (manifest.parent / config["ToolchainFile"]).resolve() if config.get("ToolchainFile") else inherited
        return [(case, owner, defaults) for child in config.get("Member", [])
                for case, owner, defaults in project_cases((manifest.parent / child).resolve(), toolchain)]
    declared = dict.fromkeys(config.get("Test", []))
    declared.update(dict.fromkeys(config.get("MemoryCheck", []), "Memory"))
    if config.get("TestDirectory"):
        for path in project_files(manifest.parent, config, "Test"):
            if path.is_relative_to(manifest.parent):
                declared.setdefault(path.relative_to(manifest.parent).as_posix(), None)
    cases = []
    for relative, kind in declared.items():
        path = Project.inside(manifest.parent, relative, "test suite")
        case = read_case(path)
        if source_role(path) != "Test":
            case.error = f"{path}: suite requires a .test.rx filename"
        if kind:
            case.kind = kind
        cases.append((case, manifest, inherited))
    return cases


def associated(case, filters):
    return not filters or any((kind, name) in case.declarations or
                              (kind == "Class" and any(category == "Method" and method.rsplit(".", 1)[0] == name
                                                       for category, method in case.declarations))
                              for kind, name in filters)


def selection(paths, filters=(), kinds=(), verify_only=False):
    selected = {}
    for given in paths:
        path = given.resolve()
        if path.is_dir():
            candidates = []
            for directory in (path, *path.parents):
                for manifest in sorted(directory.glob("*.rxp")):
                    if Parser(manifest).manifest()["Kind"] in {"Project", "Package"}:
                        candidates.extend(item for item in project_cases(manifest)
                                          if item[0].subject and item[0].subject.is_relative_to(path))
            candidates.extend((read_case(test), owning_manifest(test), None) for test in directory_tests(path))
        elif path.suffix == ".rxp":
            load(path, validate_tests=False)
            candidates = project_cases(path)
        elif source_role(path) == "Test":
            candidates = [(read_case(path), owning_manifest(path), None)]
        else:
            if not path.is_file():
                raise FormatError(f"missing test target {path}")
            owner = owning_manifest(path)
            pool = project_cases(owner) if owner else []
            pool += [(read_case(test), owner, None) for test in directory_tests(path.parent)]
            candidates = [item for item in pool if item[0].subject == path and associated(item[0], filters)
                          and (not kinds or item[0].kind in kinds)]
            if not candidates:
                candidates = [(Case(path, static=True, skip=None if verify_only else "No associated tests selected"), owner, None)]
        for case, owner, inherited in candidates:
            if (not case.static and not case.error and
                    (not associated(case, filters) or (kinds and case.kind not in kinds))):
                continue
            owner = owner or (owning_manifest(case.subject) if case.subject else None)
            selected.setdefault(case.path, (case, owner, inherited))
    return list(selected.values())


def run_process(command, timeout):
    options = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == "nt" else {"start_new_session": True}
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, **options) as process:
        try:
            stdout, stderr = process.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            if os.name == "nt":
                subprocess.run(["taskkill", "/T", "/F", "/PID", str(process.pid)], stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, check=False, timeout=5)
                if process.poll() is None:
                    process.kill()
            else:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
            stdout, stderr = process.communicate()
            return 124, stdout, stderr + b"\nTest command timed out.\n"
        return process.returncode, stdout, stderr


def text(stdout, stderr):
    return (stdout + stderr).decode("utf-8", errors="replace").strip()


def tracked_test_heap(path, case):
    module = path.read_text(encoding="utf-8")
    if re.search(r"(?m)^declare (?:[^\n ]+ )?[^\n]*@rx_mem_", module):
        raise FormatError("heap test contracts require system allocations visible to the verified IR")
    allocation = re.search(r"(?m)^declare ptr @malloc\((i32|i64)\)$", module)
    if not allocation:
        return
    width = allocation[1]
    size = "%size" if width == "i64" else "%wide"
    widen = "" if width == "i64" else "  %wide = zext i32 %size to i64\n"
    module = re.sub(r"(?m)^(?!declare )(.*?)(?<![\w.])@malloc\b", r"\1@robix.test.allocate", module)
    module = re.sub(r"(?m)^(?!declare )(.*?)(?<![\w.])@free\b", r"\1@robix.test.release", module)
    module, count = re.subn(r"(?m)^(define i32 )@main\(\)", r"\1@robix.test.original()", module)
    if count != 1:
        raise FormatError("a heap-checked test requires a zero-argument entry point")
    module += f"""
@robix.test.live = internal global i64 0
@robix.test.bytes = internal global i64 0
@robix.test.peak = internal global i64 0
@robix.test.total = internal global i64 0
@robix.test.blocks = internal global [4096 x {{ ptr, i64 }}] zeroinitializer
@robix.test.exhausted = internal global i1 false

define internal ptr @robix.test.allocate({width} %size) {{
entry:
  %address = call ptr @malloc({width} %size)
  %missing = icmp eq ptr %address, null
  br i1 %missing, label %done, label %scan
scan:
  %index = phi i32 [ 0, %entry ], [ %nextIndex, %advance ]
  %slot = getelementptr [4096 x {{ ptr, i64 }}], ptr @robix.test.blocks, i32 0, i32 %index
  %prior = load ptr, ptr %slot
  %available = icmp eq ptr %prior, null
  br i1 %available, label %record, label %advance
advance:
  %nextIndex = add i32 %index, 1
  %full = icmp eq i32 %nextIndex, 4096
  br i1 %full, label %overflow, label %scan
overflow:
  store i1 true, ptr @robix.test.exhausted
  br label %done
record:
  store ptr %address, ptr %slot
  %length = getelementptr {{ ptr, i64 }}, ptr %slot, i32 0, i32 1
{widen}  store i64 {size}, ptr %length
  %live = load i64, ptr @robix.test.live
  %next = add i64 %live, 1
  store i64 %next, ptr @robix.test.live
  %liveBytes = load i64, ptr @robix.test.bytes
  %nextBytes = add i64 %liveBytes, {size}
  store i64 %nextBytes, ptr @robix.test.bytes
  %peak = load i64, ptr @robix.test.peak
  %above = icmp ugt i64 %nextBytes, %peak
  %nextPeak = select i1 %above, i64 %nextBytes, i64 %peak
  store i64 %nextPeak, ptr @robix.test.peak
  %total = load i64, ptr @robix.test.total
  %nextTotal = add i64 %total, 1
  store i64 %nextTotal, ptr @robix.test.total
  br label %done
done:
  ret ptr %address
}}

define internal void @robix.test.release(ptr %address) {{
entry:
  %missing = icmp eq ptr %address, null
  br i1 %missing, label %done, label %scan
scan:
  %index = phi i32 [ 0, %entry ], [ %nextIndex, %advance ]
  %slot = getelementptr [4096 x {{ ptr, i64 }}], ptr @robix.test.blocks, i32 0, i32 %index
  %prior = load ptr, ptr %slot
  %found = icmp eq ptr %prior, %address
  br i1 %found, label %record, label %advance
advance:
  %nextIndex = add i32 %index, 1
  %full = icmp eq i32 %nextIndex, 4096
  br i1 %full, label %done, label %scan
record:
  store ptr null, ptr %slot
  %length = getelementptr {{ ptr, i64 }}, ptr %slot, i32 0, i32 1
  %size = load i64, ptr %length
  %live = load i64, ptr @robix.test.live
  %next = sub i64 %live, 1
  store i64 %next, ptr @robix.test.live
  %liveBytes = load i64, ptr @robix.test.bytes
  %nextBytes = sub i64 %liveBytes, %size
  store i64 %nextBytes, ptr @robix.test.bytes
  br label %done
done:
  call void @free(ptr %address)
  ret void
}}

define i32 @main() {{
  %result = call i32 @robix.test.original()
  %live = load i64, ptr @robix.test.live
  %peak = load i64, ptr @robix.test.peak
  %total = load i64, ptr @robix.test.total
  %exhausted = load i1, ptr @robix.test.exhausted
  %clear = icmp uge i64 {0 if case.no_leaks else (1 << 64) - 1}, %live
  %budget = icmp ule i64 %peak, {case.heap_bytes if case.heap_bytes is not None else (1 << 64) - 1}
  %allocations = icmp ule i64 %total, {case.allocations if case.allocations is not None else (1 << 64) - 1}
  %checked = select i1 %clear, i32 %result, i32 122
  %byteStatus = select i1 %budget, i32 %checked, i32 123
  %countStatus = select i1 %allocations, i32 %byteStatus, i32 125
  %status = select i1 %exhausted, i32 126, i32 %countStatus
  ret i32 %status
}}
"""
    path.write_text(module, encoding="utf-8")


class Environment:
    def __init__(self, manifest, inherited, runner, scratch):
        self.manifest = manifest
        self.settings = {}
        self.packages = runner.package_root
        self.dependencies = {}
        self.path_names = {}
        self.diagnostic_paths = {}
        self.errors = {}
        if manifest is None:
            return
        config = load(manifest, validate_tests=False)
        fallback = {"ToolchainFile": inherited} if inherited else {}
        self.settings = Project.platform_settings(manifest, {**fallback, **config}, runner.target, runner.llvm)
        direct = requirements(config, runner.target)
        pins = recorded_pins(config, runner.target)
        if not direct and not pins:
            return
        if self.packages is not None:
            raise FormatError("PackageRoot cannot override a manifest dependency resolution")
        store = Store(runner.installed, runner.builtin, manifest, config)
        for name, requested in direct.items():
            try:
                selected = store.resolve({name: requested}, runner.target, pins, locked=True, exact_set=False)
            except (FormatError, OSError) as failure:
                self.errors[name] = str(failure)
            else:
                self.dependencies.update(selected)
        valid = {}
        for name, (candidate, alias) in self.dependencies.items():
            relative = Path(*name.split(".")).with_suffix(".rx")
            if alias == "Official":
                root = Layout.builtin(runner.build)
                package = root / name
                for filename in (candidate.config["Entry"], *candidate.config.get("Source", ())):
                    self.path_names[(package / filename).resolve()] = name
                try:
                    matches = official_bundle(root, name).integrity == candidate.integrity
                except (FormatError, OSError):
                    matches = False
                if not matches:
                    self.errors[name] = f"bundled compiler package {name} differs from the locked official source"
                    continue
            else:
                staged = (scratch / "Packages" / relative).resolve()
                self.path_names[staged] = name
                self.diagnostic_paths[staged] = package_location(runner.installed, name, candidate.version).resolve() / "Package.rx"
            valid[name] = (candidate, alias)
        self.packages = Project.stage_packages(valid, scratch, runner.build) or scratch / "Packages"
        self.packages.mkdir(exist_ok=True)

    def signature(self, path):
        path = path.resolve()
        if path in self.path_names:
            return "package:" + self.path_names[path]
        return str(path)

    def checksum(self, key):
        if key.startswith("package:"):
            name = key.removeprefix("package:")
            return self.dependencies[name][0].integrity if name not in self.errors and name in self.dependencies else None
        path = Path(key)
        return Project.file_hash(path) if path.is_file() else None

    def failed_dependency(self, dependencies, diagnostics):
        used = {self.path_names.get(path.resolve()) for path in dependencies}
        return [reason for name, reason in self.errors.items()
                if name in used or re.search(rf"(?<![\w.]){re.escape(name)}(?![\w.])", diagnostics)]

    def diagnostics(self, output):
        for staged, original in self.diagnostic_paths.items():
            output = output.replace(str(staged), str(original)).replace(staged.as_posix(), original.as_posix())
        return Trust.redact(output, self.settings)


class Runner:
    def __init__(self, build, installed, builtin, target, llvm, trusted=(), package_root=None, jobs=1,
                 no_cache=False, verify_only=False, differential=False, timeout=30):
        if jobs < 1 or timeout < 1:
            raise FormatError("Jobs and Timeout must be positive")
        self.build = build
        self.installed = installed
        self.builtin = builtin
        self.target = target
        self.llvm = llvm
        self.trusted = trusted
        self.package_root = package_root
        self.jobs = jobs
        self.no_cache = no_cache
        self.verify_only = verify_only
        self.differential = differential
        self.timeout = timeout
        self.identity = Project.compiler_inputs(build, include_packages=False)

    def execute(self, selected):
        environments = {}
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            for _, manifest, inherited in selected:
                key = (manifest, inherited)
                if key not in environments:
                    try:
                        directory = work / f"Project{len(environments)}"
                        directory.mkdir()
                        environments[key] = Environment(manifest, inherited, self, directory)
                    except (FormatError, OSError) as failure:
                        environments[key] = str(failure)
            def run_case(index):
                case, manifest, inherited = selected[index]
                environment = environments[(manifest, inherited)]
                if isinstance(environment, str):
                    return Result(str(case.path), "Failed", "Blocked", 1, details=environment)
                folder = work / f"Test{index}"
                folder.mkdir()
                return self.run(case, environment, folder)
            results = Project.schedule({index: set() for index in range(len(selected))}, self.jobs, run_case)
        return list(results.values())

    def run(self, case, env, work):
        path = str(case.path)
        if case.error:
            return Result(path, "Failed", "Blocked", 1, details=case.error)
        if not self.verify_only and not case.static and (case.skip is not None or case.target and case.target != self.target):
            return Result(path, "Skipped", "Skipped", details=case.skip or "Test target is inactive")
        reference = case.subject or case.path
        differential = self.differential or case.kind in {"Conformance", "Regression"}
        native = differential or case.kind == "Performance"
        inputs = [case.path, *([case.subject] if case.subject else [])]
        cache_root = env.manifest.parent if env.manifest else reference.parent
        if env.manifest:
            inputs.extend([env.manifest, *(cache_root / item for item in env.settings.get("TestInput", []))])
            if env.settings.get("ToolchainFile"):
                inputs.append(cache_root / env.settings["ToolchainFile"])
        budget = int(env.settings.get("StackBudget", 0)) or None
        if case.kind == "Memory" or case.budget:
            budget = min(budget, case.budget or 8192) if budget else case.budget or 8192
        strict = case.kind == "Memory" or env.settings.get("GrowthPolicy") == "Strict"
        if env.manifest:
            inputs.extend(Project.extension_inputs(env.manifest.parent, env.settings))
        identity = [self.identity, self.target, self.llvm, self.trusted, self.timeout, case.kind, budget, strict,
                    differential, native, case.static, case.skip, str(self.package_root), env.settings, str(self.installed)]
        stamp_name = hashlib.sha256(path.encode()).hexdigest()[:24] + ".json"
        if (cache_root / "Build").resolve() != cache_root / "Build":
            return Result(path, "Failed", "Blocked", 1, details="test Build directory cannot be a link")
        verify_only = self.verify_only or case.static
        category = "Verification" if verify_only else "Tests"
        Layout.allow_output(self.build, cache_root / "Build")
        stamp = Project.inside(cache_root / "Build", Cache.location(category, stamp_name), "test cache")
        try:
            key = Project.fingerprint(identity, inputs)
        except (FormatError, OSError) as failure:
            return Result(path, "Failed", "Blocked", 1, details=str(failure))
        cached = Cache.read(stamp, key) if not self.no_cache and (verify_only or case.kind != "Performance") else None
        ir = work / "Test.ll"
        report = work / "Dependencies.json"
        command = [exe(self.build, "Seed")]
        if case.static:
            command.append("--Library")
        if env.settings.get("Allocator"):
            command += ["--AllocatorMode", env.settings["Allocator"]]
        if case.kind == "Memory":
            command.append("--MemoryReport")
        if strict:
            command.append("--StrictGrowth")
        if budget:
            command += ["--StackBudget", str(budget)]
        if env.packages:
            command += ["--PackageRoot", env.packages]
        if case.diagnostics:
            command.append("--DiagnosticRecords")
        command += ["--RuntimeDiagnostics", "--ExitSettings", "2"]
        for name in self.trusted:
            command += ["--TrustPackage", name]
        sources = project_sources(env.manifest.parent, env.settings) if env.settings.get("Kind") == "Project" else ()
        for source in sources:
            if source not in inputs:
                command += ["--SourceFile", source]
        if case.subject:
            command += ["--TestSubject", case.subject]
            for kind, name in case.declarations:
                command += ["--TestDeclaration", kind, name]
        command += ["--DependencyReport", report, case.path, ir]
        status, out, err = run_process(command, self.timeout)
        diagnostics = env.diagnostics(text(out, err))
        if case.diagnostics:
            requested = Counter(case.diagnostics)
            observed = Counter((DIAGNOSTIC_LEVELS[int(match[1])], match[2])
                               for line in err.decode("utf-8", errors="replace").splitlines()
                               if (match := DIAGNOSTIC_RECORD.match(line)))
            unexpected_errors = [item for item in observed - requested if item[0] in {"Error", "Fatal"}]
            missing = requested - observed
            if missing or unexpected_errors:
                reasons = [*(f"Missing expected diagnostic {level} {code}" for level, code in missing),
                           *(f"Unexpected diagnostic {level} {code}" for level, code in unexpected_errors)]
                return Result(path, "Failed", "Blocked", 1, details="\n".join([*reasons, diagnostics]).rstrip())
            if status and any(level in {"Error", "Fatal"} for level, _ in requested):
                return Result(path, "Passed", "Skipped" if verify_only else "Passed", details=diagnostics)
        if status:
            problems = env.failed_dependency([], diagnostics)
            return Result(path, "Failed", "Blocked", status, details="\n".join(filter(None, [diagnostics, *problems])))
        heap_contract = case.no_leaks or case.heap_bytes is not None or case.allocations is not None
        if heap_contract:
            try:
                tracked_test_heap(ir, case)
            except (FormatError, OSError) as failure:
                return Result(path, "Failed", "Blocked", 1, details=str(failure))
        configured = work / "Configured.ll"
        status, out, err = run_process([exe(self.build, "EmitObject"), "--Prepare", ir, configured], self.timeout)
        if status:
            return Result(path, "Failed", "Blocked", status, details=text(out, err))
        ir = configured
        dependencies = [Path(file) for file in json.loads(report.read_text(encoding="utf-8"))]
        problems = env.failed_dependency(dependencies, diagnostics)
        if problems:
            return Result(path, "Failed", "Blocked", 1, details="\n".join(problems))
        fingerprints = {item: env.checksum(item) for item in map(env.signature, dependencies)}
        details = "\n".join(filter(None, [diagnostics, case.skip])) if verify_only else diagnostics
        record = {"Dependencies": fingerprints, "Diagnostics": details}
        if cached == record and all(fingerprints.values()):
            return Result(path, "Passed", "Skipped" if verify_only else "Cached", details=details)

        def save():
            if all(fingerprints.values()):
                Project.atomic_json(stamp, Cache.receipt(key, record))

        if verify_only:
            save()
            return Result(path, "Passed", "Skipped", details=details)
        start = time.monotonic()
        interpreted = None
        built = None
        if case.kind != "Performance" or differential:
            interpreted = run_process([exe(self.build, "Robix"), "--RunIR", "--TrustIR", ir, "--ExitReport", "Never"], self.timeout)
        if native:
            obj = work / "Test.o"
            status, out, err = run_process([exe(self.build, "EmitObject"), ir, obj, "Default", "Generic"], self.timeout)
            if status:
                return Result(path, "Passed", "Blocked", status, details=text(out, err))
            program = exe(work, "Program")
            link = ["clang", obj, Layout.support(self.build, "Host.o"), "-o", program]
            if os.name == "nt":
                link[1:1] = ["-fuse-ld=lld", "-Wl,/Brepro"]
            status, out, err = run_process(link, self.timeout)
            if status:
                return Result(path, "Passed", "Blocked", status, details=text(out, err))
            start = time.monotonic()
            built = run_process([program], self.timeout)
        elapsed = round((time.monotonic() - start) * 1000)
        if differential and interpreted != built:
            delta = f"Interpreter status {interpreted[0]}, native status {built[0]}.\n"
            delta += f"Interpreter output:\n{text(*interpreted[1:])}\nNative output:\n{text(*built[1:])}"
            return Result(path, "Passed", "Failed", 1, elapsed, env.diagnostics(delta))
        status, out, err = built if built is not None else interpreted
        if not status and case.limit is not None and elapsed > case.limit:
            return Result(path, "Passed", "Failed", 1, elapsed, f"Exceeded {case.limit} ms test limit")
        if status:
            heap_failures = {122: "TestNoLeaks detected live system allocations",
                             123: "Exceeded TestHeapBytes peak live-byte budget",
                             125: "Exceeded TestAllocations count budget",
                             126: "Heap instrumentation exceeded 4096 concurrent allocations"}
            if heap_contract and status in heap_failures:
                return Result(path, "Passed", "Failed", 1, elapsed, heap_failures[status])
            return Result(path, "Passed", "Failed", status, elapsed, env.diagnostics("\n".join(filter(None, [diagnostics, text(out, err)]))))
        if case.kind != "Performance":
            save()
        return Result(path, "Passed", "Passed", elapsed_ms=elapsed, details=diagnostics)


def present(results, machine=False):
    for result in results:
        result.details = Trust.redact(result.details)
        result.path = Trust.redact(result.path)
        if machine:
            print(json.dumps(asdict(result), ensure_ascii=True))
        else:
            suffix = ", cached" if result.verification_cached else ""
            print(f"{result.path} {result.execution} (verification {result.verification}{suffix})")
            if result.details:
                print(result.details)
    return next((result.status for result in results if result.status), 0)
