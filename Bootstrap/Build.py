"""Build and verify the native Robix bootstrap. See Bootstrap/README.md.

Recovery: install matching clang, clang++, llvm-config, LLVM C headers/library
and your platform linker/SDK. Windows builds use lld-link. Run
    python Bootstrap/Build.py build
to regenerate all stages from tracked source in Build/Bootstrap. No previous
Robix executable is needed. Use --BuildDir to select another output tree.
    python Bootstrap/Build.py compile input.rx output.exe
uses the shared Edition 1 frontend, as do the native Robixc and Robix tools
in Build/Bootstrap. SelfHost remains the smaller self-hosting bootstrap stage.
A project or package .rxp can also supply the entry point.
Run 'check App.rxp --Report' to validate a manifest and write Build/Reports,
or 'test App.rxp' to run its declared .test.rx files. Test suites begin with
optional directives such as // TestFor "../Source/Counter.rx" Method Counter.Read
and // TestKind Conformance. Use 'test Source --Class Counter' to select suites,
--VerifyOnly to check without running them, or --Differential to compare native
and interpreted results. Managed native builds run applicable suites first.

Each new compiler capability requires an automated test run by 'verify'. Add a
regression test and exercise both interpreter and native execution for runnable
behavior. Run 'verify' for two independent builds and all bootstrap checks.

Use 'platforms' to inspect the host ABI and supported and planned targets.
Projects may select Category, Kind, DefaultTarget, Runtime and Allocator in
their .rxp. Window projects can build ordinary .rx code while .rxu is reserved.
Bedrock uses the Freestanding runtime. Emit Raw produces a headerless .bin
from a linked image. Its loader must set up memory and enter at the chosen
EntryPoint. The binary begins at the first initialized loadable address.

Use 'restore App.rxp' to pin versioned dependencies, then 'build App.rxp'
to schedule its Artifact and Task blocks. Restore records exact versions and
integrity in the manifest. Only 'restore --Update' refreshes recorded pins.
Use 'publish Package.rxp --Versioned --Repository Local' to prepare a local
versioned repository. HTTPS repositories serve a Versions.json array and
Package.rx and Package.rxp inside each package/version directory. Private
repositories use CredentialEnvironment to name an environment variable.
Review projects before granting --TrustBuild App.rxp for tasks or custom link
commands. Signed versioned packages use an OpenSSH Ed25519 SigningKey. See
SECURITY.md for trust boundaries and vulnerability reporting.

The ordered source units below define the self-hosting translation unit.
Its subset is ASCII functions, extern functions, typed parameters, Int32,
Bool, Ptr, immutable locals, calls, printable unescaped string literals,
If, While and Return. The compiler reads stdin and writes GNU C11 to stdout.
Clang type-checks that intermediate and lowers it to LLVM IR. EmitObject uses
the native LLVM target through its C API. Native assembly requires explicit
trust. LLVM checks encodings and constraints. The author is responsible for
the actual register, memory and ownership behavior. Foreign execution uses
an external emulator selected with --Emulator. Host.c supplies bootstrap I/O
and text primitives. Python orchestrates builds and package resolution.
"""
import argparse
from dataclasses import asdict, replace
import hashlib
import json
import os
import re
from pathlib import Path
import shlex
import subprocess
import tempfile
import shutil
import sys
import statistics
import time

# The installed toolchain's Python modules are part of the immutable release.
if Path(__file__).resolve().parent.name == "Toolchain":
    sys.dont_write_bytecode = True

from Formats import DEFERRED_FRONTENDS, FormatError, Parser, entry, load, project_sources, source_role
import Assembly
import Benchmark
import Cache
import Distribution
import Encoding
import Layout
import NewProject
import Packages
import Performance
import PackageStore
import Project
import Release
import SourceTrivia
import Testing
import Targets
import TargetSupport
import Trust
from Performance import NativeOptions, PRESETS

HERE = Path(__file__).resolve().parent
INSTALLATION = Layout.managed_installation(HERE)
if INSTALLATION is None:
    import Components
    import Foundation
    import Generations
    import NativeToolchain
    import Phase2
    import Repository
    import Specification
    import ToolchainSource

ROOT = INSTALLATION or Repository.development_root(HERE)
INSTALLED = Path(os.environ["ROBIX_INSTALLED_ROOT"]).expanduser() if os.environ.get("ROBIX_INSTALLED_ROOT") else ROOT / "Packages/Installed"
BUILTIN = ROOT / "Packages/Builtin"
WINDOWS = os.name == "nt"
EXT = ".exe" if WINDOWS else ""
LINK = ["-fuse-ld=lld", "-Wl,/Brepro"] if WINDOWS else []
CFLAGS = ["-std=gnu11", "-O2", "-Werror=implicit-function-declaration",
          "-Werror=return-type", "-Werror=int-conversion", "-Werror=incompatible-pointer-types"]


def run(args, **kwargs):
    if not Trust.protected_environment() or {"stdout", "stderr", "capture_output"} & kwargs.keys():
        return subprocess.run(args, check=True, **kwargs)
    result = subprocess.run(args, capture_output=True, **kwargs)
    for stream, data in ((sys.stdout, result.stdout), (sys.stderr, result.stderr)):
        if data:
            text = data.decode("utf-8", errors="replace") if isinstance(data, bytes) else data
            print(Trust.redact(text), end="", file=stream)
    result.check_returncode()
    return result


def tool_info(*flags):
    return subprocess.check_output(["llvm-config", *flags], text=True).strip()


def exe(directory, name):
    return Layout.tool(directory, name)


def check_native_artifact(emitter, path, target, kind):
    run([emitter, "--CheckArtifact", path, "--Kind", kind, "--Target", target.name])


def run_native_link(command):
    result = subprocess.run(command, capture_output=True, text=True, errors="replace")
    if result.stdout:
        print(Trust.redact(result.stdout), end="")
    if result.stderr:
        print(Trust.redact(result.stderr), end="", file=sys.stderr)
    if result.returncode:
        report = (result.stdout + result.stderr).lower()
        if any(word in report for word in ("duplicate symbol", "multiple definition", "lnk2005")):
            raise FormatError("Native002: duplicate native symbol")
        if any(word in report for word in ("undefined symbol", "undefined reference", "unresolved external")):
            raise FormatError("Native005: unresolved native symbol")
        if "relocation" in report:
            raise FormatError("Link003: native linker rejected a relocation")
        raise FormatError(f"Link002: native linker failed with exit status {result.returncode}")


def lower(source, directory, includes=()):
    ir = Repository.bootstrap_output(ROOT, directory) / "module.ll"
    run(["clang", *CFLAGS, *includes, "-x", "c", "-", "-S", "-emit-llvm", "-o", ir], input=source)
    return ir


def native(ir, output, build, work):
    obj = Repository.bootstrap_output(ROOT, work) / "module.o"
    run([exe(build, "EmitObject"), ir, obj])
    run(["clang", obj, Layout.support(build, "Host.o"), *LINK, "-o", output])


def translate(frontend, source, path=None):
    env = os.environ.copy()
    env.pop("ROBIX_SOURCE_PATH", None)
    env.pop("ROBIX_PROJECT_MANIFESTS", None)
    if path:
        path = path.resolve()
        env["ROBIX_SOURCE_PATH"] = path.as_posix()
        for directory in path.parents:
            manifests = sorted(p.as_posix() for p in directory.glob("*.rxp") if p.is_file())
            if manifests:
                env["ROBIX_PROJECT_MANIFESTS"] = "\n".join(manifests)
                break
    return run([frontend], input=source, stdout=subprocess.PIPE, env=env).stdout


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bootstrap_include_flags():
    include = Repository.bootstrap_headers(ROOT)
    return ["-I", include, "-I", include / "Internal", "-I", HERE / "Bindings",
            "-I", ROOT / "Native/Include", "-I", ROOT / "Native/Platform"]


def build_drivers(directory, version=None, llvm=None):
    directory = Repository.bootstrap_output(ROOT, directory)
    Components.check_shared_dependencies(ROOT)
    version = version or Release.metadata()
    llvm = llvm or tool_info("--version")
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.+_-]*", llvm):
        raise FormatError("LLVM reported an invalid build version")
    macros = {"LANGUAGE_EDITION": "LanguageEdition", "TOOLCHAIN_RELEASE": "ToolchainRelease",
              "RUNTIME_ABI": "RuntimeAbi", "LAYOUT_VERSION": "LayoutVersion", "RELEASE_CHANNEL": "ReleaseChannel",
              "MANIFEST_SCHEMA": "ManifestSchema", "BOOTSTRAP_ABI": "BootstrapAbi"}
    flags = ["clang++", f"-std=c++{NativeToolchain.POLICY['CxxStandard']}", "-O2",
             *bootstrap_include_flags(), f'-DROBIX_LLVM_VERSION="{llvm}"',
             *(f'-DROBIX_{macro}="{version[field]}"' for macro, field in macros.items())]
    with tempfile.TemporaryDirectory(dir=directory) as temporary:
        objects = []
        for component in Repository.bootstrap_units(ROOT, "DriverShared"):
            obj = Path(temporary) / f"{component.stem}.o"
            run([*flags, "-c", component, "-o", obj])
            objects.append(obj)
        for name, implementation in (("Robixc", "Compiler"), ("Robix", "Interpreter")):
            run([*flags, *Repository.bootstrap_units(ROOT, implementation),
                 *objects, *LINK, "-o", exe(directory, name)])


def build_native_emitter(directory):
    flags = ([str(Path(tool_info("--libdir")) / "LLVM-C.lib")] if WINDOWS else
             shlex.split(tool_info("--link-shared", "--ldflags", "--libs", "--system-libs")))
    sources = Repository.bootstrap_units(ROOT, "ObjectEmitter")
    with tempfile.TemporaryDirectory(dir=directory) as scratch:
        include = Path(scratch)
        rows = ("{" + json.dumps(target.name) + ", " + json.dumps(Targets.llvm_triple(target.name)) + "},\n"
                for target in Targets.TARGETS.values())
        (include / "LLVMTargets.inc").write_text("".join(rows), encoding="ascii")
        rows = []
        for architecture, model in Targets.PROCESSOR_MODELS.items():
            for cpu, llvm in Targets.CPU_PROFILES[architecture].items():
                rows.append(f'    {{"{architecture}", "{cpu}", "{llvm}"}},\n')
        (include / "LLVMCPUs.inc").write_text("".join(rows), encoding="ascii")
        rows = []
        for architecture, model in Targets.PROCESSOR_MODELS.items():
            for index, name in enumerate(model.optional_features):
                dependencies = sum(1 << model.optional_features.index(item)
                                   for item in Targets.FEATURE_PREREQUISITES.get(name, ()))
                required = int(architecture == "ARM64" and name in {"FP", "AdvSIMD"})
                rows.append(f'    {{"{architecture}", "{name}", "{Targets.LLVM_PROCESSOR_FEATURES[name]}", '
                            f'{1 << index}, {dependencies}, {required}}},\n')
        (include / "LLVMFeatures.inc").write_text("".join(rows), encoding="ascii")
        run(["clang", *sources, "-I", include, "-I", ROOT / "Native/Include", "-I", tool_info("--includedir"), *flags,
             *LINK, "-o", exe(directory, "EmitObject")])


def build(directory, channel=None):
    native_profile = NativeToolchain.check(bootstrap=True)
    ToolchainSource.check_layout(ROOT)
    directory = Repository.bootstrap_output(ROOT, directory)
    return Generations.build(ROOT, directory,
                             lambda candidate, revision: assemble_bootstrap(
                                 candidate, revision, Release.metadata(channel), native_profile))


def assemble_bootstrap(directory, revision, version, native_profile):
    stage_root = directory / "Stages"
    stages = {f"Stage{number}": stage_root / f"Stage{number}" for number in range(4)}
    for path in stages.values():
        path.mkdir(parents=True)
    seed = exe(stages["Stage0"], "Seed")
    build_native_emitter(directory)
    includes = bootstrap_include_flags()
    run(["clang++", f"-std=c++{native_profile['CxxStandard']}", "-O2", *includes,
         *Repository.bootstrap_units(ROOT, "Seed"), *LINK,
         "-o", seed])
    # Feeding bytes on stdin avoids embedding checkout/build paths in IR.
    source = ToolchainSource.source_bundle(ROOT, "Compiler")
    unit = stages["Stage1"] / "Compiler.rx"
    unit.write_bytes(source)
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        work = Path(tmp)
        host, = Repository.bootstrap_units(ROOT, "Host")
        startup = host.read_bytes()
        host_ir = lower(startup, work, includes)
        run([exe(directory, "EmitObject"), host_ir, directory / "Host.o"])
        # Keep runtime helpers in interpreter-supported IR. Optimizing these C
        # helpers can introduce freeze and vector operations unsupported by lli.
        interpreter_host = lower(startup, work, [*includes, "-O0"])
        (directory / "Host.ll").write_bytes(interpreter_host.read_bytes())
        memory, = Repository.bootstrap_units(ROOT, "InterpreterMemory")
        interpreter_ir = lower(memory.read_bytes(), work, [*includes, "-O0"])
        (directory / "InterpreterMemory.ll").write_bytes(interpreter_ir.read_bytes())
        ir = work / "module.ll"
        # These tracked bootstrap units use the smaller Stage2 grammar and call the bundled C host.
        run([seed, "--TrustBootstrap", unit, ir])
        frontend = exe(stages["Stage1"], "Compiler")
        native(ir, frontend, directory, work)
        for name in ("Stage2", "Stage3"):
            generated = translate(frontend, source)
            (stages[name] / "Compiler.c").write_bytes(generated)
            frontend = exe(stages[name], "Compiler")
            native(lower(generated, work), frontend, directory, work)
    # Keep the established development entry points while retaining each canonical stage.
    shutil.copy2(seed, exe(directory, "Seed"))
    shutil.copy2(unit, directory / "Compiler.rx")
    for stage, alias in (("Stage1", "Stage1"), ("Stage2", "Stage2"), ("Stage3", "SelfHost")):
        shutil.copy2(exe(stages[stage], "Compiler"), exe(directory, alias))
        if stage != "Stage1":
            shutil.copy2(stages[stage] / "Compiler.c", directory / (alias + ".c"))
    llvm = tool_info("--version")
    build_drivers(directory, version, llvm)
    _, package_files = Packages.builtin_snapshot(BUILTIN, exe(directory, "Seed"))
    for relative in package_files:
        destination = directory / "Packages" / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(BUILTIN / relative, destination)
    artifacts = ["Compiler.rx", "Stage2.c", "SelfHost.c", "Host.ll", "Host.o", "InterpreterMemory.ll"]
    artifacts += [name + EXT for name in ("Seed", "EmitObject", "Stage1", "Stage2", "SelfHost", "Robix", "Robixc")]
    artifacts += [(Path("Packages") / relative).as_posix() for relative in package_files]
    stage_artifacts = {
        name: {path.name: digest(path) for path in sorted(folder.iterdir())}
        for name, folder in stages.items()
    }
    artifacts.extend(f"Stages/{stage}/{name}" for stage, files in stage_artifacts.items() for name in files)
    hashes = {name: digest(directory / name) for name in artifacts}
    if hashes["Stage2.c"] != hashes["SelfHost.c"] or hashes["Stage2" + EXT] != hashes["SelfHost" + EXT]:
        raise RuntimeError("self-compilation failed to reach a native fixed point")
    target = tool_info("--host-target")
    stage0_compiler = subprocess.check_output(["clang++", "--version"], text=True).splitlines()[0]
    provenance = {
        stage: {"ProducedBy": producer, "Target": target, "Optimization": optimization,
                "Source": revision, "Sha256": stage_artifacts[stage]}
        for stage, producer, optimization in (
            ("Stage0", stage0_compiler, "-O2"),
            ("Stage1", "Stage0", "LLVM Default Generic"),
            ("Stage2", "Stage1", "-O2 and LLVM Default Generic"),
            ("Stage3", "Stage2", "-O2 and LLVM Default Generic"),
        )
    }
    report = directory / "Reports/BootstrapEquivalence.json"
    Project.atomic_json(report, {"Stage2": stage_artifacts["Stage2"], "Stage3": stage_artifacts["Stage3"],
                                 "Equivalent": stage_artifacts["Stage2"] == stage_artifacts["Stage3"]})
    hashes[report.relative_to(directory).as_posix()] = digest(report)
    manifest = {"llvm": llvm, "target": target, "source": revision, "stage0Compiler": stage0_compiler, "release": version,
                "buildPlatform": asdict(Targets.host_identity()),
                "nativeToolchain": native_profile,
                "stages": provenance, "sha256": hashes}
    (directory / "Hashes.json").write_text(json.dumps(manifest, indent=2) + "\n")
    return manifest


def program_ir(source, build_dir, work, seed, library=False, script=False, freestanding=False,
               stack_budget=None, memory_report=False, strict_growth=False, warn_raw_exit=False,
               exit_settings=0, trusted_packages=(), package_root=None, installed=INSTALLED, respect_project=True,
               allocator=None, source_files=(), debug_info=False, library_directories=(), abi_target=None):
    manifest = Project.manifest_for(source) if respect_project else None
    if manifest:
        config = load(manifest)
        if config["Kind"] == "Project":
            selected_entry = manifest.parent / config["Entry"] if source.suffix == ".rxp" and config.get("Entry") else source
            source_files = project_sources(manifest.parent, config, selected_entry.resolve())
        host = tool_info("--host-target")
        selected_target = Targets.identify(abi_target).triple if abi_target else host
        settings = Project.platform_settings(manifest, config, selected_target, tool_info("--version"), host=host)
        if not library_directories:
            library_directories = tuple(manifest.parent / name for name in settings.get("LibraryDirectory", ()))
        allocator = allocator or settings.get("Allocator")
        locked = Project.required_packages(manifest, config, selected_target, installed, BUILTIN)
        if locked:
            if package_root is not None:
                raise FormatError("PackageRoot cannot override a manifest dependency resolution")
            package_root = Project.stage_packages(locked, work, build_dir)
        strict_growth = strict_growth or settings.get("GrowthPolicy") == "Strict"
        manifest_budget = settings.get("StackBudget")
        if manifest_budget:
            configured = stack_budget_value(manifest_budget)
            stack_budget = min(stack_budget, configured) if stack_budget is not None else configured
    source = entry(source)
    raw = work / "source.raw.ll"
    ir = work / "module.ll"
    run([exe(build_dir, "Seed"), *(["--Library"] if library else []), *(["--Script"] if script else []),
         *(["--Freestanding"] if freestanding else []),
         *(["--AbiTarget", abi_target] if abi_target else []),
         *(["--AllocatorMode", allocator] if allocator else []),
         *(["--MemoryReport"] if memory_report else []),
         *(["--StrictGrowth"] if strict_growth else []),
         *(["--StackBudget", str(stack_budget)] if stack_budget is not None else []),
         *(["--PackageRoot", package_root.resolve()] if package_root is not None else []),
         *(["--WarnRawExit"] if warn_raw_exit else []),
         *(["--DebugInfo"] if debug_info else []),
         *(["--ExitSettings", str(exit_settings)] if exit_settings else []),
         *(arg for name in trusted_packages for arg in ("--TrustPackage", name)),
         *(arg for path in library_directories for arg in ("--LibraryDirectory", Path(path).resolve())),
         *(arg for file in source_files for arg in ("--SourceFile", file.resolve())), source, raw])
    run([exe(build_dir, "EmitObject"), "--Prepare", raw, ir, *(["--Target", abi_target] if abi_target else [])])
    return ir

def interpret_ir(ir, work, runtime, host=None, *, build_dir):
    if b"; robix.native.hardware" in ir.read_bytes().splitlines():
        raise FormatError("hardware operations require native execution")
    linked = work / "program.bc"
    modules = []
    for index, source in enumerate([ir, host] if host else [ir]):
        prepared = work / f"LinkInput{index}.ll"
        run([exe(build_dir, "EmitObject"), "--Prepare", source, prepared])
        modules.append(prepared)
    memory = work / "ConfiguredMemory.ll"
    run([exe(build_dir, "EmitObject"), "--Prepare", runtime, memory])
    run(["llvm-link", "--only-needed", *modules, "-o", linked])
    textual = work / "interpreter.ll"
    run(["llvm-dis", linked, "-o", textual])
    data = textual.read_bytes()
    # The LLVM interpreter executes one thread and has no TLS support.
    for name in [b"robix.cleanup.head", b"robix.cleanup.unwinding", b"robix.growth.used"]:
        data = data.replace(b"@" + name + b" = internal thread_local global",
                            b"@" + name + b" = internal global")
    replacements = {b"llvm.trap": b"rx_interpreter_trap"}
    if WINDOWS:
        replacements.update({b"malloc": b"rx_interpreter_malloc", b"free": b"rx_interpreter_free"})
    # Rewrite both calls and stored function pointers, preserving string literals.
    names = b"|".join(re.escape(name) for name in replacements)
    symbols = re.compile(rb'"(?:[^"\\]|\\.)*"|@(' + names + rb')(?![A-Za-z0-9_.$-])')
    textual.write_bytes(symbols.sub(lambda m: b"@" + replacements[m[1]] if m[1] else m[0], data))
    run(["llvm-link", "--only-needed", textual, memory, "-o", linked])
    executable_ir = work / "interpreted.bc"
    # lli's single-threaded interpreter cannot execute atomicrmw.
    run(["opt", "-vectorize-loops=false", "-vectorize-slp=false",
         "-passes=function(loweratomic),default<O2>", linked, "-o", executable_ir])
    run(["llvm-dis", executable_ir, "-o", textual])

    def lower_extremum(match):
        width, sign, op = match.groups()
        predicate = sign + (b"lt" if op == b"min" else b"gt")
        name = b"@robix.interpreter." + sign + op + b"." + width
        return (b"\ndefine %s %s(%s %%left, %s %%right) {\n"
                b"  %%comparison = icmp %s %s %%left, %%right\n"
                b"  %%result = select i1 %%comparison, %s %%left, %s %%right\n"
                b"  ret %s %%result\n}" % (width, name, width, width, predicate, width, width, width, width))

    data = re.sub(rb"(?:^|\n)declare (i[0-9]+) @llvm\.([su])(min|max)\.i[0-9]+\([^\r\n]*\)[^\r\n]*",
                  lower_extremum, textual.read_bytes())
    data = re.sub(rb'"(?:[^"\\]|\\.)*"|@llvm\.([su](?:min|max))\.',
                  lambda match: b"@robix.interpreter." + match[1] + b"." if match[1] else match[0], data)

    textual.write_bytes(data)
    ready = work / "InterpreterReady.ll"
    run([exe(build_dir, "EmitObject"), "--Interpreter", textual, ready])
    return subprocess.run(["lli", "--force-interpreter", ready]).returncode


def run_robix_toolchain(role, source, directory, frontend):
    if source_role(source) != "Source":
        raise FormatError("the Robix toolchain prototype requires ordinary .rx source")
    ToolchainSource.shared_frontend(ROOT)
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        bundle = work / "Toolchain.rx"
        bundle.write_bytes(ToolchainSource.source_bundle(ROOT, role))
        if frontend in {"Seed", "Stage0"}:
            ir = work / "Toolchain.ll"
            run([exe(directory, "Seed"), "--TrustBootstrap", bundle, ir])
        else:
            compiler = "SelfHost" if frontend == "Stage3" else frontend
            ir = lower(translate(exe(directory, compiler), bundle.read_bytes()), work)
        tool = exe(work, role)
        native(ir, tool, directory, work)
        translated = translate(tool, source.read_bytes())
        module = lower(translated, work)
        if role == "Compiler":
            sys.stdout.buffer.write(translated)
            return 0
        return interpret_ir(module, work, Layout.support(directory, "InterpreterMemory.ll"),
                            Layout.support(directory, "Host.ll"), build_dir=directory)


def interpret_program(source, build_dir, seed=False, script=False, stack_budget=None, memory_report=False,
                      strict_growth=False, exit_report="Auto", exit_time=False, trusted_packages=(), package_root=None,
                      installed=INSTALLED, respect_project=True):
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        ir = program_ir(source, build_dir, work, seed, script=script,
                        stack_budget=stack_budget, memory_report=memory_report, strict_growth=strict_growth,
                        trusted_packages=trusted_packages, package_root=package_root, installed=installed,
                        respect_project=respect_project)
        if b"; robix.native.hardware" in ir.read_bytes().splitlines():
            raise FormatError("hardware operations require native execution")
        return subprocess.run([exe(build_dir, "Robix"), "--RunIR", "--TrustIR", ir, "--ExitReport", exit_report,
                               *(["--ExitTime"] if exit_time else [])]).returncode


def compile_program(source, output, build_dir, seed=False, emit="executable", script=False, freestanding=False,
                    stack_budget=None, memory_report=False, strict_growth=False,
                    entry_point=None, linker_script=None, link_objects=(), assembly_sources=(),
                    trusted_assembly=False, target=None, dialect="Gnu", options=None,
                    exit_report="Auto", exit_time=False, trusted_packages=(), package_root=None,
                    installed=INSTALLED, respect_project=True, link_arguments=(), allocator=None, native_target=None,
                    platform_flags=(), source_files=(), debug_info=False, link_map=False, package_native=(),
                    generated_area=None, verification_only=False, robix_modules=(), library_directories=(),
                    startup_objects=(), whole_archives=(), startup_assembly=(), image_format="Raw"):
    Layout.allow_output(build_dir, output)
    if options is None:
        manifest_profile = load(source).get("NativeProfile") if source.suffix == ".rxp" else None
        options = NativeOptions(profile=manifest_profile or "Development")
    options.validate(emit, freestanding)
    emitter = exe(build_dir, "EmitObject")
    if source.suffix.lower() in Assembly.SOURCES:
        if options != NativeOptions():
            raise FormatError("Robix optimization options require Robix source")
        if (emit not in {"object", "executable", "static", "shared", "raw", "image"} or link_objects or assembly_sources
                or startup_objects or startup_assembly or whole_archives):
            raise FormatError("standalone assembly requires a native output without supplemental objects")
        def verify_assembly(path, descriptor, kind):
            check_native_artifact(emitter, path, descriptor, kind)

        verifier = verify_assembly if emitter.is_file() else None
        if verification_only:
            with tempfile.TemporaryDirectory() as temp:
                Assembly.assemble(source, Path(temp) / output.name, emit=emit, target=target, dialect=dialect,
                                  trusted=trusted_assembly, entry_point=entry_point, linker_script=linker_script,
                                  freestanding=freestanding, verify_artifact=verifier, link=run_native_link, image_format=image_format)
            return
        if generated_area is not None:
            Layout.prepare_area(generated_area)
        Assembly.assemble(source, output, emit=emit, target=target, dialect=dialect,
                          trusted=trusted_assembly, entry_point=entry_point, linker_script=linker_script,
                          freestanding=freestanding, verify_artifact=verifier, link=run_native_link, image_format=image_format)
        return
    if native_target is None:
        native_target = Targets.compilation_target(tool_info("--host-target"), target, freestanding=freestanding)
    bare_metal = native_target.environment == "Freestanding"
    target_flags = ["--Target", native_target.name] if bare_metal else []
    if bare_metal and (not freestanding or options.clang_backend or options.cpu == "Native"):
        raise FormatError("Target002: bare-metal code generation requires Freestanding, a target CPU, and the LLVM object backend")
    windows = native_target.system == "Windows"
    if windows and options.code_model == "Large":
        raise FormatError("Large code model requires an ELF target")
    library_directories = Targets.library_search_paths(
        (*library_directories, *(Path(flag[2:]) for flag in platform_flags if flag.startswith("-L"))), native_target)
    processor = Targets.processor_selection(native_target, options.cpu, options.features)
    if options.clang_backend and processor["Portability"] == "TargetSpecific":
        raise FormatError("Target004: LTO and PGO currently require a portable or Native CPU selection")
    raw = emit in {"raw", "image"}
    linked_image = emit == "executable" or raw
    if raw and not freestanding:
        raise FormatError("raw and image outputs require a Freestanding Runtime")
    if image_format != "Raw" and (emit != "image" or windows):
        raise FormatError("ImageFormat IntelHex requires a freestanding ELF image output")
    if link_map and not (linked_image or emit == "shared"):
        raise FormatError("LinkMap requires a linked output")
    if assembly_sources and (emit != "executable" or not trusted_assembly):
        raise FormatError("AssemblySource requires executable output and --TrustedAssembly")
    if link_objects and (not (linked_image or emit == "shared") or any(
            x.suffix.lower() not in {".o", ".obj", ".a", ".lib"} for x in link_objects)):
        raise FormatError("LinkObject requires existing files and executable, shared or raw output")
    for library in link_objects:
        if not library.is_file():
            raise FormatError(f"native library or object is missing or inaccessible: {library}")
    if link_arguments and not (linked_image or emit == "shared"):
        raise FormatError("LinkArgument requires executable, shared or raw output")
    if entry_point and (not freestanding or not linked_image or
                        not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.$]*", entry_point)):
        raise FormatError("EntryPoint requires a valid symbol and freestanding executable output")
    if freestanding and linked_image and not entry_point:
        raise FormatError("freestanding executable output requires --EntryPoint")
    if (startup_objects or startup_assembly) and (not linked_image or not freestanding):
        raise FormatError("Link001: startup inputs require freestanding executable output")
    if startup_assembly and not trusted_assembly:
        raise FormatError("StartupAssembly requires --TrustedAssembly")
    if whole_archives and not (linked_image or emit == "shared"):
        raise FormatError("Link001: WholeArchive requires a linked output")
    startup_objects = [path.resolve() for path in startup_objects]
    whole_archives = [path.resolve() for path in whole_archives]
    for path in startup_objects:
        check_native_artifact(emitter, path, native_target, "Object")
    for path in whole_archives:
        check_native_artifact(emitter, path, native_target, "Static")
    if freestanding and emit == "shared":
        raise FormatError("freestanding shared libraries are unsupported")
    if linker_script and (not linked_image or windows):
        raise FormatError("LinkerScript requires executable output with an ELF linker")
    if linker_script and not linker_script.is_file():
        raise FormatError(f"cannot read linker script {linker_script}")
    if source_role(entry(source)) == "Test":
        raise FormatError("use test for .test.rx sources; tests are excluded from production artifacts")
    protected = {".rx", ".rxp", ".rxu", ".rx3d", ".rxlock", ".lock"}
    formats = {"executable": {"", ".exe", ".out", ".elf"}, "object": {".o", ".obj"}, "raw": {".bin"},
               "image": {".img"}, "ir": {".ll"}, "bitcode": {".bc"},
               "assembly": {".s", ".asm"}, "static": {".a", ".lib"},
               "shared": {".dll", ".so", ".dylib"}}
    versioned_elf = emit == "shared" and not windows and Targets.elf_shared_filename(output.name)
    if output.suffix.lower() in protected or (output.suffix.lower() not in formats[emit] and not versioned_elf):
        raise FormatError(f"{output}: invalid destination for {emit} output")
    if respect_project and emit != "assembly":
        selected = Testing.selection([source])
        if source.suffix == ".rxp":
            selected = [item for item in selected if item[0].subject in {None, entry(source).resolve()}]
        prebuild_tests(selected, build_dir, installed, trusted_packages, package_root=package_root)
    scratch = output.parent
    if generated_area is not None and not verification_only:
        Layout.prepare_area(generated_area)
        scratch = Project.inside(generated_area, "Temp", "native compilation workspace")
        scratch.mkdir(exist_ok=True)
        output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=None if verification_only else scratch) as tmp:
        work = Path(tmp)
        debug_info = debug_info or options.profile == "Debug"
        ir = program_ir(source, build_dir, work, seed, library=emit != "executable" or bool(entry_point), script=script, freestanding=freestanding,
                        stack_budget=stack_budget, memory_report=memory_report,
                        strict_growth=strict_growth or options.profile == "RealTime",
                        warn_raw_exit=emit == "executable" and not freestanding,
                        exit_settings={"Auto": 0, "Always": 1, "Never": 2}[exit_report] | (4 if exit_time else 0),
                        trusted_packages=trusted_packages, package_root=package_root, installed=installed,
                        respect_project=respect_project, allocator=allocator, source_files=source_files, debug_info=debug_info,
                        library_directories=library_directories, abi_target=native_target.name if bare_metal else None)
        run(["opt", "-passes=verify", "-disable-output", ir])
        directives = re.findall(rb"(?m)^; robix\.[^\r\n]+", ir.read_bytes())
        binary_imports = dict(re.findall(rb"(?m)^; robix\.binary\.import ([A-Za-z0-9_.$]+) ([^\r\n]+)", ir.read_bytes()))
        if robix_modules or binary_imports:
            if any(path.suffix != ".bc" or not path.is_file() for path in robix_modules):
                raise FormatError("LinkRobix requires existing .bc modules")
            if not robix_modules:
                raise FormatError("binary package declarations require LinkRobix inputs")
            emitter = exe(build_dir, "EmitObject")
            target = ("--Target", native_target.name)
            consumer = work / "PackageConsumer.ll"
            run([emitter, "--Prepare", ir, consumer, *target])

            def abi_info(module):
                return json.loads(subprocess.check_output([emitter, "--AbiInfo", module, *target], text=True))

            version = abi_info(consumer)["Version"]
            exports = {}
            owners = {}
            for module in robix_modules:
                abi = abi_info(module)
                if not version or abi["Version"] != version:
                    raise FormatError(f"{module.name}: incompatible Robix internal ABI version")
                for name, signature in abi["Exports"].items():
                    if name in owners:
                        raise FormatError(f"Native002: duplicate Robix binary symbol {name} in {owners[name]} and {module.name}")
                    owners[name] = module.name
                    exports[name] = signature
            for name, signature in binary_imports.items():
                name, signature = name.decode("ascii"), signature.decode("ascii")
                if exports.get(name) != signature:
                    raise FormatError(f"Native005: {name}: missing or incompatible Robix binary definition, expected {signature}")
            linked = work / "PackageLinked.ll"
            run(["llvm-link", "-S", consumer, *robix_modules, "-o", linked])
            with linked.open("ab") as stream:
                stream.write(b"\n" + b"\n".join(directives) + b"\n")
            ir = linked
        if options.processor_flags():
            configured = work / "Processor.ll"
            run([exe(build_dir, "EmitObject"), "--Prepare", ir, configured, *options.processor_flags(), *target_flags])
            ir = configured
        declared_libraries = re.findall(rb"(?m)^; robix\.native\.library ([A-Za-z0-9][A-Za-z0-9._-]*\.(?:a|lib))\r?$",
                                        ir.read_bytes())
        native_libraries = [Targets.find_native_archive(entry(source), name.decode("ascii"), native_target,
                                                         library_directories) for name in declared_libraries]
        if b"; robix.packages" in ir.read_bytes().splitlines():
            pruned = work / "pruned.ll"
            run(["opt", "-passes=globaldce", "-S", ir, "-o", pruned])
            ir = pruned
        if options.profile == "RealTime" and b"; robix.heap.allocate" in ir.read_bytes():
            raise FormatError("RealTime profile requires allocation-free Robix code")
        if verification_only:
            return
        if respect_project and (linked_image or emit == "shared"):
            manifest = Project.manifest_for(source)
            if manifest:
                config = load(manifest)
                selected = Project.required_packages(manifest, config, native_target.triple, installed, BUILTIN)
                package_native = Project.native_inputs(manifest, config, selected, native_target)
        expected_runtime = None

        def verify_library_role(path, artifact):
            nonlocal expected_runtime
            role = artifact["Role"]
            check_native_artifact(emitter, path, native_target, role)
            if role == "Shared" and not windows:
                Targets.check_library_soname(path, path.name)
            if role == "Shared":
                versions = Targets.shared_runtime_abis(path, windows)
                declared = artifact.get("RuntimeAbi")
                if versions or declared:
                    if expected_runtime is None:
                        info = subprocess.check_output([emitter, "--TargetInfo", "--Target", native_target.name], text=True)
                        expected_runtime = json.loads(info)["NativeRuntimeAbi"]
                    if versions != {expected_runtime} or (declared and int(declared) != expected_runtime):
                        raise FormatError(f"Native006: {path.name} requires an incompatible Robix runtime ABI")

        dependency_links, runtime_files = Project.stage_native_inputs(work, output, package_native, windows,
                                                                      verify_library_role)
        for artifact, _ in package_native:
            required = Targets.feature_settings(native_target, ",".join("+" + item for item in artifact.get("RequireFeature", ())))
            if not required.keys() <= set(processor["EnabledFeatures"]):
                raise FormatError(f"Target004: {artifact['File']} requires processor features {', '.join(required)}")
        if runtime_files and freestanding:
            raise FormatError("freestanding outputs cannot require shared package libraries")
        additional = [*link_objects, *native_libraries, *dependency_links]
        if (set(whole_archives) | set(startup_objects)).intersection(path.resolve() for path in additional):
            raise FormatError("Link001: a startup object or whole archive cannot also be a regular link input")
        if len(set(whole_archives)) != len(whole_archives) or len(set(startup_objects)) != len(startup_objects):
            raise FormatError("Link001: duplicate startup object or whole archive")
        for artifact in additional:
            check_native_artifact(emitter, artifact, native_target, "Link")
        for index, assembly_file in enumerate(startup_assembly):
            startup = work / f"Startup{index}.o"
            Assembly.assemble(assembly_file, startup, trusted=True, target=native_target.triple, dialect=dialect)
            check_native_artifact(emitter, startup, native_target, "Object")
            startup_objects.append(startup)
        if assembly_sources:
            contracts = set(re.findall(rb"(?m)^; robix\.assembly\.contract ([^\r\n]+)\r?$", ir.read_bytes()))
            if not contracts:
                raise FormatError("linked assembly requires a Robix AssemblyContract")
            for index, asm in enumerate(assembly_sources):
                addition = work / f"assembly{index}.o"
                Assembly.assemble(asm, addition, trusted=True, target=native_target.triple, dialect=dialect)
                symbols = subprocess.check_output(["llvm-nm", "--format=posix", "--extern-only",
                                                   "--defined-only", addition])
                exports = {line.split()[0] for line in symbols.splitlines() if line.split()}
                if not exports or not exports <= contracts:
                    raise FormatError(f"{asm}: every exported assembly symbol requires an AssemblyContract")
                additional.append(addition)
        ir = options.optimize(ir, work)
        result = work / "Final" / output.name
        result.parent.mkdir()
        custom_linker = any(flag.startswith(("-fuse-ld=", "--ld-path=")) for flag in platform_flags)
        base_link_flags = [] if custom_linker or not (linked_image or emit == "shared") else Targets.linker_driver(
            native_target, source.parent)
        elimination = ["-Wl,/opt:ref" if windows else "-Wl,--gc-sections"] if options.eliminate_unused else []
        map_file = work / "Link.map"
        import_copy = None
        staged_map = Targets.map_linker_options(windows, map_file) if link_map else []
        whole = Targets.whole_archive_options(windows, whole_archives)
        debug_link = ["-Wl,/debug:dwarf"] if windows and debug_info else []
        runtime_link = ["-Wl,--disable-new-dtags,-rpath,$ORIGIN"] if runtime_files and not windows else []
        if linked_image:
            obj = work / "module.o"
            run([*options.object_command(exe(build_dir, "EmitObject"), ir, obj, freestanding=freestanding, windows=windows),
                 *target_flags])
            check_native_artifact(emitter, obj, native_target, "Link" if options.lto else "Object")
            link_flags = options.linker_flags(base_link_flags)
            runtime_objects = [] if freestanding else [Layout.support(build_dir, "Host.o")]
            objects = Targets.ordered_link_inputs(obj, [path.resolve() for path in additional], runtime_objects,
                                                  startup_objects, whole)
            if freestanding:
                link_flags += Targets.entry_linker_options(windows, entry_point, raw=raw)
            pie = options.effective_pie(freestanding)
            if not freestanding and pie != "Auto":
                if windows:
                    link_flags += Targets.linker_arguments("/dynamicbase" if pie == "On" else "/dynamicbase:no")
                else:
                    link_flags += ["-pie" if pie == "On" else "-no-pie"]
            if linker_script:
                link_flags += Targets.linker_arguments("-T", linker_script.resolve())
            image = work / ("image.exe" if windows else "image.elf") if raw else result
            if bare_metal:
                arguments = Targets.bare_metal_arguments([*platform_flags, *link_arguments])
                linker = next((flag[10:] for flag in platform_flags if flag.startswith("--ld-path=")), None)
                run_native_link(Targets.bare_metal_link(native_target, objects, image, entry_point, linker_script,
                    linker=linker, options=[*arguments, *(["--gc-sections"] if options.eliminate_unused else []),
                                            *(["-Map", map_file] if link_map else [])]))
            else:
                run_native_link(["clang", *objects, *link_flags, *elimination, *platform_flags, *link_arguments,
                                 *staged_map, *debug_link, *runtime_link, *Targets.link_output_options(image)])
            role = "Executable" if freestanding or pie == "Auto" else "ExecutablePIE" if pie == "On" else "ExecutableFixed"
            check_native_artifact(emitter, image, native_target, role)
            if freestanding:
                Targets.check_freestanding(image, windows)
            if raw:
                Targets.raw_image(image, result, windows, image_format)
        elif emit == "assembly":
            run([exe(build_dir, "EmitObject"), "--Assembly", ir, result, PRESETS[options.profile][2],
                 "Generic", *options.processor_flags(), *target_flags, *options.native_placement(freestanding)])
        elif emit == "ir":
            shutil.copyfile(ir, result)
        elif emit == "bitcode":
            run(["llvm-as", ir, "-o", result])
        else:
            obj = work / "module.o"
            run([*options.object_command(exe(build_dir, "EmitObject"), ir, obj, freestanding=freestanding, windows=windows),
                 *target_flags])
            check_native_artifact(emitter, obj, native_target, "Object")
            if emit == "object":
                shutil.copyfile(obj, result)
            elif emit == "static":
                run(["llvm-ar", "rcsD", result, obj])
                check_native_artifact(emitter, result, native_target, "Static")
            else:
                exports = []
                if windows:
                    defined = subprocess.check_output(["llvm-nm", "--format=posix", "--extern-only",
                                                       "--defined-only", obj], text=True)
                    exports = ["-Wl,/export:" + name for name in Targets.managed_library_exports(defined)]
                    info = subprocess.check_output([emitter, "--TargetInfo", "--Target", native_target.name], text=True)
                    exports.append(f"-Wl,/export:rx_RobixRuntimeAbiV{json.loads(info)['NativeRuntimeAbi']}")
                    import_library = work / (output.stem + ".Import.lib")
                    exports.append(f"-Wl,/implib:{import_library}")
                else:
                    exports = ["-Wl,-z,defs", "-Xlinker", "-soname", "-Xlinker", output.name]
                objects = Targets.ordered_link_inputs(obj, additional, [Layout.support(build_dir, "Host.o")], whole=whole)
                run_native_link(["clang", "-shared", *objects, *base_link_flags, *elimination,
                                 *platform_flags, *exports, *link_arguments, *staged_map, *debug_link, *runtime_link,
                                 *Targets.link_output_options(result)])
                check_native_artifact(emitter, result, native_target, "Shared")
                if not windows:
                    Targets.check_library_soname(result, output.name)
                if windows and import_library.is_file():
                    check_native_artifact(emitter, import_library, native_target, "Import")
                    destination = output.with_name(import_library.name)
                    Layout.allow_output(build_dir, destination)
                    import_copy = (import_library, destination)
                elif windows and exports[:-1]:
                    raise FormatError("Native006: Windows linker did not generate the requested import library")
        if link_map:
            if not map_file.is_file() or not map_file.stat().st_size:
                raise FormatError("Link004: linker did not produce the requested map")
            symbols = Project.inside(generated_area, "Symbols", "native debugging output") if generated_area else output.parent
            Project.atomic_copy(map_file, symbols / (output.name + ".map"))
        if import_copy:
            Project.atomic_copy(*import_copy)
        for library, path in runtime_files:
            if not path.exists():
                Project.atomic_copy(library, path)
        os.replace(result, output)


def verify(report=None):
    components = Components.check(ROOT)
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        first = root / "first"
        expected = build(first)
        expected["bootstrapComponents"] = {"Mapped": sum(item["State"] == "Mapped" for item in components),
                                           "Reserved": sum(item["State"] == "Reserved" for item in components)}
        independent = build(root / "independent")
        for artifact, checksum in expected["sha256"].items():
            if independent["sha256"][artifact] != checksum:
                raise RuntimeError("independent clean builds differ for " + artifact)
        run([sys.executable, "-B", HERE / "Tests/SeedSmoke.py", exe(first, "Seed")])
        for name, status, seed in [("Bootstrap", 42, False), ("ExitStatus", 42, False),
                                   ("ObjectExitCode", 7, True), ("Functions", 42, True)]:
            app = exe(root, "example")
            compile_program(ROOT / "Examples" / (name + ".rx"), app, first, seed)
            if subprocess.run([app]).returncode != status:
                raise RuntimeError("incorrect native result: " + name)
        typed = root / "Typed.rx"
        typed.write_text("""
Struct Box<T> { Var stored: T; }
Function Choose(value: Bool): Int32 { Return 0; }
Overload Function Choose(value: Int32): Int32 { Return value; }
Function Add<Const Offset: Int32>(value: Int32): Int32 { Return value + Offset; }
Function Main(): Int32 {
    Var box = Box<Int32>(40);
    Return Choose(Add<2>(box.stored));
}
""")
        typed_app = exe(root, "typed")
        compile_program(typed, typed_app, first, seed=True)
        if subprocess.run([typed_app]).returncode != 42 or interpret_program(typed, first, seed=True) != 42:
            raise RuntimeError("compile and interpret disagree on the Edition 1 type system")
        memory = root / "Memory.rx"
        memory.write_text("""
Function Main(): Int32 {
    Var arena = Arena(2);
    Var region = Region(2);
    Var pool = Pool(1);
    Var first = GroupAdd(arena, 10);
    Var second = GroupAdd(region, 12);
    Var oldSlot = GroupAdd(pool, 0);
    If (GroupRemove(pool, oldSlot) == False) { Return 1; }
    Var slot = GroupAdd(pool, 20);
    Var shared = Share(GroupRead(arena, first) + GroupRead(region, second) + GroupRead(pool, slot));
    Var weak = Weak(shared);
    Var clone = CloneShared(shared);
    DropShared(shared);
    If (WeakAlive(weak) == False) { Return 2; }
    Var locked = LockWeak(weak);
    Var result = ReadShared(locked);
    DropShared(clone);
    DropShared(locked);
    If (WeakAlive(weak)) { Return 3; }
    Return result;
}
""")
        compile_program(memory, typed_app, first, seed=True)
        if subprocess.run([typed_app]).returncode != 42 or interpret_program(memory, first, seed=True) != 42:
            raise RuntimeError("group, shared or weak ownership returned the wrong result")
        memory.write_text("Function Answer(): Int32 { Var value = 42; Return value; }")
        freestanding = root / "answer.o"
        compile_program(memory, freestanding, first, emit="object", freestanding=True)
        if subprocess.check_output(["llvm-nm", "--undefined-only", freestanding]).strip():
            raise RuntimeError("freestanding object depends on a runtime")
        memory.write_text("Function Answer(): Int32 { Var cell = Own(42); Return ReadCell(cell); }")
        rejected = subprocess.run([exe(first, "Seed"), "--Library", "--Freestanding",
                                   memory, root / "memory.ll"], capture_output=True)
        if rejected.returncode == 0 or b"hosted allocation" not in rejected.stderr:
            raise RuntimeError("freestanding profile accepted hosted allocation")
        budgeted = root / "Budgeted.rx"
        budgeted.write_text("Function Main(): Int32 { Return 42; }")
        budget_manifest = root / "Budgeted.rxp"
        budget_manifest.write_text('Project Budgeted { Entry = "Budgeted.rx"; StackBudget = "2048"; }')
        compile_program(budget_manifest, typed_app, first)
        if subprocess.run([typed_app]).returncode != 42 or interpret_program(budget_manifest, first) != 42:
            raise RuntimeError("manifest stack budget changed program behavior")
        budget_manifest.write_text('Project Budgeted { Entry = "Budgeted.rx"; StackBudget = "100"; }')
        with tempfile.TemporaryDirectory(dir=root) as budget_tmp:
            try:
                program_ir(budget_manifest, first, Path(budget_tmp), False)
            except subprocess.CalledProcessError:
                pass
            else:
                raise RuntimeError("manifest stack budget was bypassed")
        bounded = root / "Bounded.rx"
        bounded.write_text("""
Function Main(): Int32 {
    Var cache = Cache(1);
    Var old = GroupAdd(cache, 0);
    Var latest = GroupAdd(cache, 21);
    If (GroupRemove(cache, old)) { Return 1; }
    Var queue = Queue(1);
    If (QueueOffer(queue, 21) == False) { Return 2; }
    If (QueueOffer(queue, 99)) { Return 3; }
    If (GroupLiveBytes(queue) != UInt64(4)) { Return 4; }
    Var stored = QueueTake(queue);
    If (GroupLiveBytes(queue) != UInt64(0)) { Return 5; }
    If (GroupReservedBytes(queue) == UInt64(0)) { Return 6; }
    Return GroupRead(cache, latest) + stored;
}
""")
        compile_program(bounded, typed_app, first, strict_growth=True)
        if subprocess.run([typed_app]).returncode != 42 or interpret_program(bounded, first, strict_growth=True) != 42:
            raise RuntimeError("bounded containers disagreed in native or interpreted execution")
        if WINDOWS:
            startup = root / "Startup.rx"
            startup.write_text("""
Extern Function Reserve(bytes: USize): Ptr?;
Extern Function Dispose(address: Ptr): Void;
Allocator Portable = Reserve, Dispose;
Function Start(): Int32 {
    Var cell = OwnWith(Portable, 42);
    Return ReadCell(cell);
}
Section Start = ".rxcode";
""")
            allocator = root / "Allocation.c"
            allocator.write_text("""
#include <stddef.h>
#include <stdint.h>
static uint32_t cell;
static int used;
void *rx_Reserve(size_t bytes) {
    if (used || bytes != sizeof cell) return 0;
    used = 1;
    return &cell;
}
void rx_Dispose(void *address) {
    if (address == &cell) used = 0;
}
""")
            portable = root / "Allocation.o"
            run(["clang", "-ffreestanding", "-fno-stack-protector", "-c", allocator, "-o", portable])
            bare = exe(root, "startup")
            compile_program(startup, bare, first, freestanding=True, entry_point="Robix.Start",
                            link_objects=[portable])
            imports = subprocess.check_output(["llvm-readobj", "--coff-imports", "--sections", bare], text=True)
            if "Import {" in imports or ".rxcode" not in imports:
                raise RuntimeError("freestanding program imported a hosted runtime or lost its section")
            if subprocess.run([bare]).returncode != 42:
                raise RuntimeError("freestanding startup returned the wrong result")
        if subprocess.check_output(["clang", "-dumpmachine"], text=True).startswith("x86_64"):
            interrupt = root / "Handler.rx"
            interrupt.write_text("""
Permit Hardware;
Interrupt Function Tick(frame: Ptr): Void { Return; }
Section Tick = ".rxirq";
""")
            handler = root / "Handler.o"
            compile_program(interrupt, handler, first, emit="object", freestanding=True,
                            stack_budget=2048)
            assembly = subprocess.check_output(["llvm-objdump", "-d", handler], text=True)
            if "iretq" not in assembly or ".rxirq" not in assembly:
                raise RuntimeError("interrupt handler lost its native return or section")

        if WINDOWS or sys.platform.startswith(("linux", "darwin")):
            dma = root / "Transfer.rx"
            dma.write_text("""
Permit Hardware;
Unsafe Extern Function Submit(address: Ptr, bytes: USize, direction: Int32): Bool;
DmaContract CopyBack = Submit, Bidirectional;
Function Main(): Int32 {
    Var storage = PinnedBuffer(2);
    BufferWrite(storage, 0, 19);
    BufferWrite(storage, 1, 23);
    If (Unsafe(DmaTransfer(CopyBack, storage)) == False) { Return 1; }
    Return BufferRead(storage, 0);
}
""")
            callback = root / "Driver.c"
            callback.write_text("""
#include <stddef.h>
#include <stdint.h>
_Bool rx_Submit(void *address, size_t bytes, int32_t direction) {
    if (!address || bytes != 2 * sizeof(int32_t) || direction != 3) return 0;
    int32_t *cells = address;
    cells[0] += cells[1];
    return 1;
}
""")
            driver = root / "Driver.o"
            run(["clang", "-c", callback, "-o", driver])
            compile_program(dma, typed_app, first, seed=True, link_objects=[driver])
            if subprocess.run([typed_app]).returncode != 42:
                raise RuntimeError("DMA test callback did not receive usable pinned storage")
            try:
                interpret_program(dma, first, seed=True)
            except FormatError as error:
                if "hardware operations require native execution" not in str(error):
                    raise
            else:
                raise RuntimeError("interpreter accepted native hardware operations")
        if Assembly.host_target().startswith("x86_64") and sys.platform != "darwin":
            external_asm = root / "Answer.s"
            external_asm.write_text(".text\n.globl rx_Answer\nrx_Answer:\n movl $42, %eax\n retq\n")
            bridge = root / "Bridge.rx"
            bridge.write_text("""
Permit Hardware;
Unsafe Extern Function Answer(): Int32;
AssemblyContract Answer = NoMemory, NoOwnership;
Function Main(): Int32 { Return Unsafe(Answer()); }
""")
            compile_program(bridge, typed_app, first, seed=True, assembly_sources=[external_asm],
                            trusted_assembly=True)
            if subprocess.run([typed_app]).returncode != 42:
                raise RuntimeError("linked native assembly returned the wrong result")
            external_asm.write_text(external_asm.read_text().replace("rx_Answer", "main"))
            if Assembly.run_assembly(external_asm, trusted=True) != 42:
                raise RuntimeError("standalone native assembly returned the wrong result")
            obj = root / "Answer.o"
            Assembly.assemble(external_asm, obj, trusted=True)
            if "retq" not in subprocess.check_output(["llvm-objdump", "-d", obj], text=True):
                raise RuntimeError("standalone assembly did not emit the expected instructions")

        foreign_asm = root / "Foreign.s"
        foreign_asm.write_text(".text\n.globl _start\n_start:\n mov x0, #42\n mov x8, #93\n svc #0\n")
        foreign_exec = root / "Foreign.elf"
        Assembly.assemble(foreign_asm, foreign_exec, emit="executable", target="aarch64-unknown-linux-gnu",
                          trusted=True, entry_point="_start")
        headers = subprocess.check_output(["llvm-readobj", "--file-headers", foreign_exec], text=True)
        if "EM_AARCH64" not in headers:
            raise RuntimeError("foreign assembly did not produce an AArch64 executable")
        emulator = shutil.which("qemu-aarch64")
        if emulator and Assembly.run_assembly(foreign_asm, trusted=True, target="aarch64-unknown-linux-gnu",
                                              entry_point="_start", emulator=emulator) != 42:
            raise RuntimeError("foreign assembly returned the wrong result under QEMU")
        system_emulator = shutil.which("qemu-system-aarch64")
        if WINDOWS and system_emulator:
            firmware = root / "Firmware.s"
            firmware.write_text("""
.text
.globl _start
_start:
    mov x0, #0x20
    adr x1, result
    hlt #0xf000
1:  b 1b
.balign 8
result:
    .quad 0x20026
    .quad 42
""")
            script = root / "Firmware.ld"
            script.write_text("ENTRY(_start) SECTIONS { . = 0x40080000; .text : { *(.text*) } }")
            options = ["-machine", "virt", "-cpu", "cortex-a57", "-nographic", "-semihosting", "-kernel"]
            if Assembly.run_assembly(firmware, trusted=True, target="aarch64-none-elf",
                                     entry_point="_start", emulator=system_emulator,
                                     emulator_args=options, linker_script=script) != 42:
                raise RuntimeError("AArch64 firmware returned the wrong result under QEMU")
        optimized = root / "Optimized.rx"
        optimized.write_text("""
Function Identity(value: Int32): Int32 { Return value; }
Function Fixed(): Int32 {
    Var scratch = Buffer(4);
    BufferWrite(scratch, 2, 42);
    Return Identity(BufferRead(scratch, 2));
}
Function Checked(index: Int32): Int32 {
    Var scratch = Buffer(4);
    BufferWrite(scratch, index, 42);
    Return BufferRead(scratch, index);
}
Function Main(): Int32 { Return Fixed(); }
""")
        for profile in PRESETS:
            compile_program(optimized, typed_app, first, seed=True, options=NativeOptions(profile))
            if subprocess.run([typed_app]).returncode != 42:
                raise RuntimeError("native profile changed program behavior: " + profile)
        with tempfile.TemporaryDirectory(dir=root) as directory:
            work = Path(directory)
            ir = program_ir(optimized, first, work, True)
            lowered = NativeOptions("Release").optimize(ir, work).read_text()
            fixed = lowered.split("@Robix.Fixed(", 1)[1].split("}", 1)[0]
            checked = lowered.split("@Robix.Checked(", 1)[1].split("}", 1)[0]
            if "alloca" in fixed or "call i32 @Robix.Identity" in fixed or "ret i32 42" not in fixed:
                raise RuntimeError("optimization missed scalar promotion or inlining")
            if "llvm.trap" not in checked or "br i1" not in checked:
                raise RuntimeError("optimization removed a required dynamic bounds check")
        resource_dir = Path(subprocess.check_output(["clang", "--print-resource-dir"], text=True).strip())
        if shutil.which("llvm-profdata") and any(resource_dir.rglob("*clang_rt.profile*")):
            training = exe(root, "training")
            compile_program(optimized, training, first, seed=True,
                            options=NativeOptions("Release", profile_generate=True))
            raw = root / "Training.profraw"
            environment = dict(os.environ, LLVM_PROFILE_FILE=str(raw))
            if subprocess.run([training], env=environment).returncode != 42:
                raise RuntimeError("PGO training changed program behavior")
            profile = root / "Training.profdata"
            run(["llvm-profdata", "merge", raw, "-o", profile])
            compile_program(optimized, typed_app, first, seed=True,
                            options=NativeOptions("Release", cpu="Native", lto=True, profile_use=profile))
            if subprocess.run([typed_app]).returncode != 42:
                raise RuntimeError("LTO with PGO changed program behavior")
        compiler_tool = exe(first, "Robixc")
        interpreter_tool = exe(first, "Robix")
        source = ROOT / "Examples/Functions.rx"
        same = exe(root, "Same")
        run([compiler_tool, source, same, "--Cpu", "Native"])
        if subprocess.run([same]).returncode != 42 or subprocess.run([interpreter_tool, source]).returncode != 42:
            raise RuntimeError("native compiler and interpreter disagreed on a common source file")
        run([compiler_tool, source, "--Verify"])
        invalid = root / "Rejected.rx"
        for program, code in [
            ("Function Main(): Int32 { Return True; }", "Type001"),
            ("Function Main(): Int32 { Var cell = Allocate(42); Return ReadCell(cell); }", "Ownership002"),
        ]:
            invalid.write_text(program)
            outputs = [subprocess.run([tool, invalid, "--Verify", "--Json"], capture_output=True)
                       for tool in (compiler_tool, interpreter_tool)]
            records = [[entry for entry in map(json.loads, output.stderr.splitlines()) if entry["Code"] != "Exit001"]
                       for output in outputs]
            if any(output.returncode != 1 or not any(entry["Code"] == code for entry in entries)
                   for output, entries in zip(outputs, records)):
                raise RuntimeError("native tools accepted unverified Robix code")
            if records[0] != records[1]:
                raise RuntimeError("native tools produced different frontend diagnostics")
        run([sys.executable, "-B", ROOT / "Tests/Diagnostics.py", compiler_tool, interpreter_tool, root / "Diagnostics"])
        run([sys.executable, "-B", ROOT / "Tests/ExitCodes.py", compiler_tool, interpreter_tool, root / "ExitCodes"])
        run([sys.executable, "-B", ROOT / "Tests/PackageArchitecture.py", compiler_tool, interpreter_tool, root / "PackageArchitecture"])
        run([sys.executable, "-B", ROOT / "Tests/DynamicLet.py", compiler_tool, interpreter_tool, root / "DynamicLet"])
        run([sys.executable, "-B", ROOT / "Tests/ProjectManagement.py", first, root / "ProjectManagement"])
        run([sys.executable, "-B", ROOT / "Tests/TestingWorkflow.py", first, root / "TestingWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/PlatformWorkflow.py", first, root / "PlatformWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/TrustWorkflow.py", first, root / "TrustWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/DistributionWorkflow.py", first, root / "DistributionWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/EncodingWorkflow.py", first, root / "EncodingWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/LexicalWorkflow.py", first, root / "LexicalWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/IdentifierWorkflow.py", first, root / "IdentifierWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/KeywordWorkflow.py", first, root / "KeywordWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/Modifiers.py", first, root / "Modifiers"])
        run([sys.executable, "-B", ROOT / "Tests/SyntaxRegistry.py", first, root / "SyntaxRegistry"])
        run([sys.executable, "-B", ROOT / "Tests/CommentWorkflow.py", first, root / "CommentWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/NumericWorkflow.py", first, root / "NumericWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/LiteralWorkflow.py", first, root / "LiteralWorkflow"])
        run([sys.executable, "-B", ROOT / "Tests/PackageImports.py", first, root / "PackageImports"])
        run([sys.executable, "-B", ROOT / "Tests/CompilationUnits.py", first, root / "CompilationUnits"])
        run([sys.executable, "-B", ROOT / "Tests/Bindings.py", first, root / "Bindings"])
        run([sys.executable, "-B", ROOT / "Tests/TypeGrammar.py", first, root / "TypeGrammar"])
        run([sys.executable, "-B", ROOT / "Tests/Primitives.py", first, root / "Primitives"])
        run([sys.executable, "-B", ROOT / "Tests/Expressions.py", first, root / "Expressions"])
        run([sys.executable, "-B", ROOT / "Tests/Operators.py", first, root / "Operators"])
        run([sys.executable, "-B", ROOT / "Tests/EqualityConversions.py", first, root / "EqualityConversions"])
        run([sys.executable, "-B", ROOT / "Tests/Blocks.py", first, root / "Blocks"])
        run([sys.executable, "-B", ROOT / "Tests/ControlFlow.py", first, root / "ControlFlow"])
        run([sys.executable, "-B", ROOT / "Tests/FunctionCalls.py", first, root / "FunctionCalls"])
        run([sys.executable, "-B", ROOT / "Tests/Callables.py", first, root / "Callables"])
        run([sys.executable, "-B", ROOT / "Tests/Classes.py", first, root / "Classes"])
        run([sys.executable, "-B", ROOT / "Tests/Lifecycle.py", first, root / "Lifecycle"])
        run([sys.executable, "-B", ROOT / "Tests/Structs.py", first, root / "Structs"])
        run([sys.executable, "-B", ROOT / "Tests/Interfaces.py", first, root / "Interfaces"])
        run([sys.executable, "-B", ROOT / "Tests/Properties.py", first, root / "Properties"])
        run([sys.executable, "-B", ROOT / "Tests/Generics.py", first, root / "Generics"])
        run([sys.executable, "-B", ROOT / "Tests/Nullability.py", first, root / "Nullability"])
        run([sys.executable, "-B", ROOT / "Tests/OwnershipTransfers.py", first, root / "OwnershipTransfers"])
        run([sys.executable, "-B", ROOT / "Tests/MemoryGrowth.py", first, root / "MemoryGrowth"])
        run([sys.executable, "-B", ROOT / "Tests/NativeAccess.py", first, root / "NativeAccess"])
        run([sys.executable, "-B", ROOT / "Tests/NativeCompiler.py", first, root / "NativeCompiler"])
        run([sys.executable, "-B", ROOT / "Tests/RepositoryLayout.py", first, root / "RepositoryLayout"])
        run([sys.executable, "-B", ROOT / "Tests/BootstrapGenerations.py", first, root / "BootstrapGenerations"])
        run([sys.executable, "-B", ROOT / "Tests/BuiltinLayout.py", first, root / "BuiltinLayout"])
        run([sys.executable, "-B", ROOT / "Tests/PackageCatalog.py", first, root / "PackageCatalog"])
        run([sys.executable, "-B", ROOT / "Tests/InstalledStorage.py", root / "InstalledStorage"])
        run([sys.executable, "-B", ROOT / "Tests/ArtifactFormats.py", first, root / "ArtifactFormats"])
        run([sys.executable, "-B", ROOT / "Tests/BuildLayout.py", first, root / "BuildLayout"])
        run([sys.executable, "-B", ROOT / "Tests/ProjectTemplates.py", first, root / "ProjectTemplates"])
        run([sys.executable, "-B", ROOT / "Tests/InteractiveSyntax.py", first, root / "InteractiveSyntax"])
        run([sys.executable, "-B", ROOT / "Tests/InterpreterVerification.py", first, root / "InterpreterVerification"])
        session_root = root / "Session"
        (session_root / "Packages").mkdir(parents=True)
        (session_root / "Packages/MathTools.rx").write_text(
            "Function Increment(value: Int32): Int32 { Return value + 1; }")
        session = run([interpreter_tool, "--Json", "--Color", "Always"], cwd=session_root, input=(
            "Import MathTools;\n"
            ":Define Const VALUE = 41;\n"
            "Function Next(value: Int32): Int32 {\n"
            "    Return Increment(value);\n"
            "}\n"
            ":Eval Next(VALUE)\n"
            "Mut Var counter: Int32 = 100000;\n"
            "counter = counter + 1\n"
            ":Inspect counter\n"
            ":Type counter\n"
            ":Define Function Rejected(): Int32 { Return False; }\n"
            ":Eval (counter +\n"
            ":Cancel\n"
            ":Eval True\n"
            ":Eval 0 - 2147483647 - 1\n"
            ":Memory\n"
            ":Reset\n"
            ":Eval counter\n"
            ":Quit\n"
        ), capture_output=True, text=True)
        if "\x1b" in session.stdout + session.stderr:
            raise RuntimeError("machine-readable session included ANSI codes")
        events = {(event["Event"], event["Value"]) for event in map(json.loads, session.stdout.splitlines())}
        diagnostics = [event["Message"] for event in map(json.loads, session.stderr.splitlines())
                       if event["Severity"] == "Error"]
        expected_events = {("Result", "42"), ("Inspection", "Int32 (4-byte scalar) = 100001"),
                           ("Type", "Int32"), ("Cancelled", "Input cancelled"), ("Result", "True"),
                           ("Result", "-2147483648"), ("Reset", "Session reset")}
        if (not expected_events <= events or len(diagnostics) != 2 or
                not any("unknown value 'counter'" in error for error in diagnostics)):
            raise RuntimeError(f"interactive session state, inspection or cancellation failed\n"
                               f"{session.stdout}{session.stderr}")
        prompts = run([interpreter_tool, "--Color", "Never"], input=":Eval (1 +\n 2)\n:Quit\n",
                      capture_output=True, text=True).stdout
        if "> . 3" not in prompts or "\x1b" in prompts:
            raise RuntimeError("primary or continuation prompt ignored monochrome mode")
        for command, name in [(interpreter_tool, "Robix"), (compiler_tool, "Robixc")]:
            colored = run([command, "--Version", "--Color", "Always"], capture_output=True, text=True).stdout
            plain = run([command, "--Version", "--Color", "Never"], capture_output=True, text=True).stdout
            if colored.count("\x1b[") < len(name) * 2 or "\x1b" in plain or name + " " + Layout.RELEASE not in plain:
                raise RuntimeError("terminal branding or color mode failed")
        trace = root / "Trace.rx"
        trace.write_text("""
Function Main(): Int32 {
    Var counter = Own(42);
    Var rawPointer = Unsafe(Address(counter));
    Return Unsafe(Load(rawPointer));
}
""")
        observed = subprocess.run([interpreter_tool, trace, "--Debug"], capture_output=True, text=True)
        if observed.returncode != 42 or "[Interpreter001]" not in observed.stderr or (
            "Volatile load" not in observed.stdout + observed.stderr
        ):
            raise RuntimeError("interpreter trace did not preserve the result or show volatile loads")
        for invalid in [b"Function Main(): Int32 { Return 2147483648; }",
                        b"Function Main(): Int32 { Return Main(1 2); }"]:
            rejected = subprocess.run([exe(first, "SelfHost")], input=invalid, capture_output=True)
            if rejected.returncode == 0:
                raise RuntimeError("accepted invalid seed syntax")
        # A native binding is still an API declaration. It cannot replace a
        # compiler primitive or become implicitly available to source programs.
        case = root / "Boundary.rx"
        for declaration in ["Function Load(): Int32 { Return 1; }",
                            "Extern Function Ptr(): Int32;"]:
            case.write_text(declaration + " Function Main(): Int32 { Return 0; }")
            for command in [[exe(first, "Seed"), case, root / "boundary.ll"], [exe(first, "SelfHost")]]:
                rejected = subprocess.run(command, input=case.read_bytes(), capture_output=True)
                if rejected.returncode == 0:
                    raise RuntimeError("accepted a redeclaration of a compiler primitive")
        packages = root / "Packages"
        packages.mkdir()
        shutil.copyfile(ROOT / "Examples/Packages/Bits.rx", packages / "Bits.rx")
        case.write_text("Function Main(): Int32 { Return Toggle(1); }")
        unresolved = subprocess.run([exe(first, "Seed"), case, root / "boundary.ll"], capture_output=True)
        if unresolved.returncode == 0 or b"unknown value 'Toggle'" not in unresolved.stderr:
            raise RuntimeError("expected an unresolved package API without its import")
        case.write_text("Import Bits; " + case.read_text())
        if interpret_program(case, first, seed=True) != 32:
            raise RuntimeError("imported Bits.Toggle returned the wrong result")
        invalid_type = b"Function Main(): Int32 { Return True; }"
        generated = translate(exe(first, "SelfHost"), invalid_type)
        rejected = subprocess.run(["clang", *CFLAGS, "-x", "c", "-", "-fsyntax-only"],
                                  input=generated, capture_output=True)
        if rejected.returncode == 0:
            raise RuntimeError("accepted Bool as Int32")
        expected["benchmark"] = Benchmark.compare(exe(first, "Seed"), rounds=3)
        expected["foundation"] = Foundation.check(ROOT)
        expected["specification"] = Specification.check(ROOT)
        expected["phase2Acceptance"] = Phase2.check_record(ROOT)
        expected["specification"]["SharedFrontendExamples"] = Specification.check_frontend_overlap(
            exe(first, "Seed"), exe(first, "SelfHost"), root / "SharedFrontend", CFLAGS)
        if report:
            Project.atomic_json(report, expected)
        print(json.dumps(expected, indent=2))


def package_quality(manifest, build_dir, rounds):
    config = load(manifest)
    if config["Kind"] != "Package" or rounds < 1:
        raise FormatError("package-check requires a package manifest and positive Rounds")
    for relative in config.get("Test", []):
        if interpret_program(manifest.parent / relative, build_dir, exit_report="Never"):
            raise FormatError(f"package test failed: {relative}")
    for relative in config.get("MemoryCheck", []):
        if interpret_program(manifest.parent / relative, build_dir, stack_budget=8192,
                             strict_growth=True, memory_report=True, exit_report="Never"):
            raise FormatError(f"package memory check failed: {relative}")
    with tempfile.TemporaryDirectory() as temporary:
        artifact = exe(Path(temporary), "PackageBenchmark")
        for relative in config.get("Benchmark", []):
            compile_program(manifest.parent / relative, artifact, build_dir,
                            options=NativeOptions("Release"), exit_report="Never")
            samples = []
            for _ in range(rounds):
                begin = time.perf_counter()
                run([artifact], timeout=30)
                samples.append((time.perf_counter() - begin) * 1000)
            print(f"{relative} median {statistics.median(samples):.3f} ms ({rounds} runs)")


def publish_package(manifest, repository, build_dir, trusted):
    def verify_source(source, root):
        with tempfile.TemporaryDirectory() as temporary:
            ir = program_ir(source, build_dir, Path(temporary), True, library=True,
                            package_root=root, trusted_packages=trusted)
            run(["opt", "-passes=verify", "-disable-output", ir])
    return Packages.publish(manifest, repository, verify_source, exe(build_dir, "Seed"))


def stack_budget_value(value):
    if not re.fullmatch(r"[1-9][0-9]{0,18}", str(value)):
        raise FormatError("StackBudget requires a positive byte count")
    return int(value)


def setting_flag(settings, key):
    value = settings.get(key, "False")
    if value not in {"True", "False"}:
        raise FormatError(f"{key} requires True or False")
    return value == "True"


def project_members(manifest, inherited=None):
    manifest = manifest.resolve()
    config = load(manifest)
    if config["Kind"] != "Workspace":
        yield manifest, inherited
        return
    toolchain = (manifest.parent / config["ToolchainFile"]).resolve() if "ToolchainFile" in config else inherited
    for relative in config.get("Member", []):
        yield from project_members(manifest.parent / relative, toolchain)


def restore_project(manifest, target, installed, update):
    report = {}
    for member, _ in project_members(manifest):
        config = load(member)
        direct = PackageStore.requirements(config, target)
        pins = PackageStore.recorded_pins(config, target)
        if not direct and not pins:
            continue
        parser = Parser(member)
        if parser.original != member.read_bytes() or config != Parser(member, parser.original).manifest():
            raise FormatError("manifest changed before restoration; retry")
        store = PackageStore.Store(installed, BUILTIN, member, config)
        selected = store.resolve(direct, target, {} if update else pins)
        for candidate, source in selected.values():
            if source != "Official":
                store.install(candidate)
        records = PackageStore.resolution_records(selected)
        PackageStore.update_resolution(member, parser, target, records)
        report[str(member)] = records
    return report


def versioned_publish(manifest, repository, build_dir, installed, trusted, signing_key=None):
    config = load(manifest)
    if config["Kind"] != "Package" or not config.get("Entry") or not config.get("Version"):
        raise FormatError("publish requires a Package manifest with Entry and Version")
    source = Project.inside(manifest.resolve().parent, config["Entry"], "Package entry")
    data, (name, version), originals = Packages.source_payload(exe(build_dir, "Seed"), source)
    if name.split(".")[0].casefold() == "robix" or name.rsplit(".", 1)[-1] != config["Name"] or version != config["Version"]:
        raise FormatError("source and manifest identities must match in a nonreserved namespace")
    # Publish portable dependency metadata, excluding local tasks and repository configuration.
    quote = json.dumps
    lines = [f'Package {config["Name"]} {{ Version = {quote(version)}; Entry = "Package.rx";']
    for role in ("License", "Attribution"):
        lines.extend(f"  {role} = {quote(filename)};" for filename in config.get(role, ()))
    for artifact, fields in config.get("NativeArtifact", {}).items():
        settings = " ".join(f"{key} = {quote(value)};" for key, value in fields.items())
        lines.append(f"  NativeArtifact {quote(artifact)} {{ {settings} }}")
    def dependency_values(spec):
        return " ".join(f"{field} = {quote(spec[field])};"
                        for field in ("Requested", "Resolved", "Integrity", "Source") if field in spec)
    for dep_name, dep in sorted(config.get("Dependency", {}).items()):
        lines.append(f"  Dependency {quote(dep_name)} {{ {dependency_values(dep)}")
        for target, spec in sorted(dep.get("Target", {}).items()):
            lines.append(f"    Target {quote(target)} {{ {dependency_values(spec)} }}")
        lines.append("  }")
    lines.append("}")
    assets = tuple((filename, PackageStore.bounded_file(manifest.resolve().parent / filename, PackageStore.ASSET_LIMIT))
                   for filename in PackageStore.support_names(config))
    candidate = PackageStore.bundle(name, version, data, ("\n".join(lines) + "\n").encode(), assets=assets)
    target = tool_info("--host-target")
    selected = Project.required_packages(manifest, config, target, installed, BUILTIN)
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        package_root = Project.stage_packages(selected, work, build_dir)
        if originals:
            original = Packages.stage_sources(work / "Sources", originals)
            ir = program_ir(original, build_dir, work, True, library=True,
                            package_root=package_root, trusted_packages=trusted, respect_project=False)
            run(["opt", "-passes=verify", "-disable-output", ir])
        staged = work / source.name
        staged.write_bytes(data)
        ir = program_ir(staged, build_dir, work, True, library=True,
                        package_root=package_root, trusted_packages=trusted, respect_project=False)
        run(["opt", "-passes=verify", "-disable-output", ir])
    if signing_key:
        candidate = replace(candidate, signature=Trust.sign(candidate, signing_key))
    published = PackageStore.Store(repository, BUILTIN, manifest, config).install(candidate)
    return {"Name": name, "Version": version, "Integrity": candidate.integrity, "Directory": str(published)}


def compile_artifact(project, job, source, links, package_root, trusted, *, verification_only=False):
    config = {**project.settings, **job.config}
    emit = Project.EMIT[job.config["Emit"]]
    options = NativeOptions(project.profile or config.get("NativeProfile", "Development"),
                            config.get("Cpu", "Generic"),
                            setting_flag(config if emit == "executable" else job.config, "Lto"),
                            features=config.get("ProcessorFeatures", ""), relocation=config.get("Relocation", "Auto"),
                            pie=config.get("PIE", "Auto") if emit in {"executable", "raw", "image"} else "Auto",
                            code_model=config.get("CodeModel", "Default"))
    linked = emit in {"executable", "shared", "raw", "image"}
    linked_shared = dict(project.linked_shared_inputs(links)) if linked else {}
    objects = (*project.sources(job)[1:], *(path for path in links if path not in linked_shared))
    arguments = (project.settings.get("LinkArgument", []) if linked else []) + job.config.get("LinkArgument", [])
    budget = stack_budget_value(config["StackBudget"]) if "StackBudget" in config else None
    freestanding, allocator = Project.runtime(config)
    compile_program(source, job.output, project.build_dir, True, emit=emit, options=options,
                    freestanding=freestanding, allocator=allocator,
                    entry_point=config.get("EntryPoint") if emit in {"executable", "raw", "image"} else None,
                    linker_script=project.root / config["LinkerScript"]
                    if emit in {"executable", "raw", "image"} and "LinkerScript" in config else None,
                    link_objects=objects, link_arguments=arguments, stack_budget=budget,
                    strict_growth=config.get("GrowthPolicy") == "Strict", exit_report="Never",
                    trusted_packages=trusted, package_root=package_root, respect_project=False,
                    native_target=project.native_target,
                    source_files=project_sources(project.root, config, source.resolve())
                    if config["Kind"] == "Project" else (),
                    platform_flags=Targets.linker_options(project.native_target, project.root, config),
                    package_native=[*Project.native_inputs(project.manifest, project.config, project.selected, project.native_target),
                                    *((record, Project.bounded_file(path, Project.ASSET_LIMIT)) for path, record in linked_shared.items())]
                    if linked else (), generated_area=project.output_area(config),
                    startup_objects=[Project.inside(project.root, name, "StartupObject")
                                     for name in (job.config if not linked else config).get("StartupObject", ())],
                    startup_assembly=[Project.inside(project.root, name, "StartupAssembly")
                                      for name in config.get("StartupAssembly", ())] if linked else (),
                    trusted_assembly=bool(config.get("StartupAssembly")),
                    image_format=config.get("ImageFormat", "Raw") if emit == "image" else "Raw",
                    whole_archives=[Project.inside(project.root, name, "WholeArchive")
                                    for name in (job.config if not linked else config).get("WholeArchive", ())],
                    debug_info=setting_flag(config, "DebugInfo"), link_map=setting_flag(config, "LinkMap"),
                    verification_only=verification_only)


def prebuild_tests(selected, build_dir, installed, trusted, jobs=1, no_cache=False, package_root=None):
    selected = [entry for entry in selected if not entry[0].static]
    if not selected:
        return
    runner = Testing.Runner(build_dir, installed, BUILTIN, tool_info("--host-target"), tool_info("--version"),
                            trusted, package_root, jobs, True)
    if Testing.present(runner.execute(selected)):
        raise FormatError("pre-build tests failed; native compilation was blocked")


def test_operation(paths, build_dir, args):
    target = tool_info("--host-target")
    if args.target and not Targets.same(args.target, target):
        raise FormatError(f"test execution requires the host toolchain target {target}")
    if args.jobs < 1 or args.timeout < 1:
        raise FormatError("Jobs and Timeout must be positive")
    filters = [*(("Function", name) for name in args.functions),
               *(("Method", name) for name in args.methods),
               *(("Class", name) for name in args.classes)]
    selected = Testing.selection(paths, filters, args.kinds, args.verify_only)
    if not selected:
        return Testing.present([Testing.Result(", ".join(map(str, paths)), "Skipped", "Skipped",
                                               details="No tests matched the selection")], args.json)
    runner = Testing.Runner(build_dir, args.installed_root, BUILTIN, target, tool_info("--version"),
                            args.trusted_packages, args.package_root, args.jobs, args.no_cache,
                            args.verify_only, args.differential, args.timeout)
    return Testing.present(runner.execute(selected), args.json)


def project_operation(source, build_dir, args):
    target = tool_info("--host-target")
    llvm = tool_info("--version")
    if args.jobs < 1:
        raise FormatError("Jobs must be positive")
    members = list(dict.fromkeys(project_members(source)))
    projects = [Project.Project(path, build_dir, target, llvm, args.installed_root, BUILTIN,
                                args.profile, inherited, args.target) for path, inherited in members]
    allowed = {path.resolve() for path in args.trusted_builds}
    for project in projects:
        project.authorize_build(allowed)
    if len({project.manifest for project in projects}) != len(projects):
        raise FormatError("workspace members have conflicting toolchain selections")
    outputs = [job.output for project in projects for job in project.jobs.values()]
    if len(set(outputs)) != len(outputs):
        raise FormatError("workspace members declare overlapping outputs")
    # Keep a single job pool per member so Jobs always bounds subprocess concurrency.
    for project in projects:
        project.invocation["TrustPackage"] = sorted(set(args.trusted_packages))
        selected = Testing.project_cases(project.manifest, project.toolchain)
        has_native = any(job.kind == "Artifact" and job.config["Emit"] != "Assembly" for job in project.jobs.values())
        before = None
        if selected and has_native:
            def before():
                prebuild_tests(selected, build_dir, args.installed_root, args.trusted_packages, args.jobs, args.no_cache)
        test_inputs = {case.subject for case, _, _ in selected if case.subject and case.skip is None}
        outcomes = project.build(args.jobs, args.no_cache,
                                 lambda *parameters: compile_artifact(*parameters, args.trusted_packages),
                                 before, test_inputs,
                                 verify_native=lambda *parameters: compile_artifact(
                                     *parameters, args.trusted_packages, verification_only=True))
        for name, outcome in outcomes.items():
            print(f"{project.manifest.stem}/{name} {outcome}")
    return 0


def main():
    if INSTALLATION is not None:
        TargetSupport.require_host(INSTALLATION, Layout.require_installation(INSTALLATION))
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--BuildDir", dest="build_dir", type=Path, default=INSTALLATION or ROOT / "Build/Bootstrap")
    sub = parser.add_subparsers(dest="command", required=True)
    build_cmd = sub.add_parser("build")
    build_cmd.add_argument("manifest", type=Path, nargs="?", help="build a project instead of the bootstrap")
    build_cmd.add_argument("--Channel", dest="channel", choices=Release.CHANNELS, help="build identity for the bootstrap")
    clean_cmd = sub.add_parser("clean", help="remove an owned target and profile build directory")
    clean_cmd.add_argument("source", type=Path)
    clean_cmd.add_argument("--Target", dest="target")
    clean_cmd.add_argument("--Profile", dest="profile", choices=tuple(PRESETS))
    clean_cmd.add_argument("--Cache", dest="cache", action="store_true", help="remove only generated cache records")
    verify_cmd = sub.add_parser("verify")
    if not INSTALLATION:
        native_cmd = sub.add_parser("toolchain-check", help="report and verify the selected LLVM toolchain")
        native_cmd.add_argument("--Bootstrap", action="store_true", help="check C++ and LLVM build dependencies")
        native_cmd.add_argument("--Probe", action="store_true", help="build, inspect, and run a native probe")
        native_cmd.add_argument("--Policy", action="store_true", help="show supported hosts, versions, and tool delivery")
        import Conformance

        conformance_cmd = sub.add_parser("conformance", help="run selected development conformance groups")
        conformance_cmd.add_argument("--Suite", action="append", choices=tuple(Conformance.GROUPS))
        conformance_cmd.add_argument("--List", action="store_true")
    sub.add_parser("phase1-check", help="check the Phase 1 acceptance record and Phase 2 handoff")
    phase3_cmd = sub.add_parser("phase3-check", help="verify the Phase 3 repository and distribution")
    phase3_cmd.add_argument("release", type=Path)
    phase3_cmd.add_argument("--CMake", default="cmake")
    phase3_cmd.add_argument("--ArchitectureOnly", action="store_true", help="verify section 3.36 only")
    sub.add_parser("specification-check", help="check the editioned EBNF and conformance examples")
    sub.add_parser("bootstrap-components", help="report the development bootstrap component inventory")
    rollback_cmd = sub.add_parser("bootstrap-rollback", help="activate a verified bootstrap generation")
    rollback_cmd.add_argument("generation")
    new_cmd = sub.add_parser("new", help="create an Application, Canvas or Bedrock project")
    new_cmd.add_argument("destination", nargs="?")
    new_cmd.add_argument("--Name", dest="name", help="project name when generating in the current directory")
    new_cmd.add_argument("--Category", dest="category", choices=tuple(NewProject.PROJECT_KINDS))
    new_cmd.add_argument("--Kind", dest="kind")
    new_cmd.add_argument("--NoTests", dest="no_tests", action="store_true")
    new_cmd.add_argument("--Templates", dest="templates", action="store_true", help="list available and reserved templates")
    new_cmd.add_argument("--Assets", dest="assets", action="store_true", help="include an Assets directory")
    new_cmd.add_argument("--Tools", dest="tools", action="store_true", help="include a Tools directory")
    task_cmd = sub.add_parser("task", help="run a trusted project task and its task dependencies")
    task_cmd.add_argument("manifest", type=Path)
    task_cmd.add_argument("name")
    task_cmd.add_argument("--TrustBuild", dest="trusted_builds", action="append", default=[], type=Path)
    task_cmd.add_argument("--NoCache", dest="no_cache", action="store_true")
    sub.add_parser("robix-toolchain-layout", help="verify the Robix implementation tree and project roles")
    toolchain_cmd = sub.add_parser("robix-toolchain", help="exercise the Robix-written toolchain subset")
    toolchain_cmd.add_argument("role", choices=("Compiler", "Interpreter"))
    toolchain_cmd.add_argument("source", type=Path)
    toolchain_cmd.add_argument("--Frontend", choices=("Seed", "Stage0", "Stage1", "Stage2", "Stage3", "SelfHost"), default="Seed",
                               help="frontend used to build the Robix-written executable")
    phase2_cmd = sub.add_parser("phase2-check", help="verify the Phase 2 acceptance criteria")
    phase2_mode = phase2_cmd.add_mutually_exclusive_group()
    phase2_mode.add_argument("--Criterion", help="run one acceptance criterion by checklist ID")
    phase2_mode.add_argument("--RecordOnly", action="store_true", help="validate the published acceptance record")
    sub.add_parser("keywords", help="show the Edition 1 keyword registry as JSON lines")
    sub.add_parser("syntax-registry", help="show the Edition 1 package syntax registry as JSON lines")
    sub.add_parser("diagnostic-registry", help="show provisional diagnostic families and specification sections")
    tokens_cmd = sub.add_parser("tokens", help="show Edition 1 source tokens and trivia as JSON lines")
    tokens_cmd.add_argument("source", type=Path)
    format_cmd = sub.add_parser("format", help="remove trailing whitespace outside comments and literals")
    format_cmd.add_argument("source", type=Path)
    format_cmd.add_argument("--Check", dest="check", action="store_true", help="check formatting without printing source")
    docs_cmd = sub.add_parser("documentation-comments", help="extract standalone documentation comments as JSON")
    docs_cmd.add_argument("source", type=Path)
    verify_cmd.add_argument("--Report", dest="report", type=Path, help="save build hashes and benchmark results as JSON")
    distribute_cmd = sub.add_parser("distribute", help="stage a relocatable Robix installation from a verified bootstrap build")
    distribute_cmd.add_argument("destination", type=Path, nargs="?", help="defaults to Build/Release for this host and channel")
    distribute_cmd.add_argument("--Minimal", dest="minimal", action="store_true", help="omit reserved cross-target components")
    distribute_cmd.add_argument("--IncludeDocumentation", action="store_true", help="stage completed end-user guides")
    distribute_cmd.add_argument("--CrossTarget", dest="cross_targets", action="append", default=[],
                                choices=tuple(Targets.TARGETS), help="stage the selected cross-target toolchain reference")
    distribution_check = sub.add_parser("check-distribution", help="verify the installed layout and immutable file hashes")
    toolchain_install = sub.add_parser("install-toolchain", help="install a verified staged Robix release")
    toolchain_install.add_argument("release", type=Path)
    operation = toolchain_install.add_mutually_exclusive_group()
    operation.add_argument("--Update", action="store_true")
    operation.add_argument("--Repair", action="store_true")
    toolchain_uninstall = sub.add_parser("uninstall-toolchain", help="remove a managed Robix installation")
    toolchain_uninstall.add_argument("--RemovePackages", action="store_true")
    toolchain_path = sub.add_parser("toolchain-path", help="print the selected installation's Bin path")
    for command in (toolchain_install, toolchain_uninstall, toolchain_path):
        scope = command.add_mutually_exclusive_group()
        scope.add_argument("--Root", type=Path)
        scope.add_argument("--System", action="store_true")
    distribution_check.add_argument("directory", type=Path)
    sub.add_parser("capabilities", help="show language, ABI, platform and package availability")
    sub.add_parser("packages", help="list the standard package domains and available capabilities")
    platform_cmd = sub.add_parser("platforms", help="show host, build platform and selected target identities")
    platform_cmd.add_argument("--Target", help="inspect a registered target without enabling code generation")
    platform_cmd.add_argument("--Runtime", choices=("Hosted", "Freestanding"))
    platform_cmd.add_argument("--Profile", choices=tuple(PRESETS), default="Development")
    platform_cmd.add_argument("--DetectHardware", action="store_true", help="query the native host CPU and extensions")
    platform_cmd.add_argument("--Cpu", default="Generic")
    platform_cmd.add_argument("--Features", default="")
    layout_cmd = sub.add_parser("target-layout", help="inspect LLVM ABI layouts for target storage types")
    layout_cmd.add_argument("--Arguments", help="comma-separated C scalar argument kinds")
    layout_cmd.add_argument("--Target")
    layout_cmd.add_argument("--Input", type=Path, help="query global types in an LLVM IR file")
    layout_cmd.add_argument("--VerifyAgainst", type=Path, help="require the published layout probes in this LLVM IR baseline")
    artifact_cmd = sub.add_parser("verify-artifact", help="verify a native object, executable or library")
    artifact_cmd.add_argument("artifact", type=Path)
    artifact_cmd.add_argument("--Target", required=True)
    artifact_cmd.add_argument("--Kind", required=True, choices=("Object", "Executable", "Shared", "Static", "Import", "Link"))
    publish_cmd = sub.add_parser("publish", help="verify and publish package source to a local repository")
    publish_cmd.add_argument("manifest", type=Path)
    publish_cmd.add_argument("--Repository", dest="repository", type=Path, required=True)
    publish_cmd.add_argument("--Versioned", dest="versioned", action="store_true", help="publish an immutable package version")
    publish_cmd.add_argument("--SigningKey", dest="signing_key", type=Path, help="OpenSSH key for versioned publishing")
    restore_cmd = sub.add_parser("restore", help="restore packages and record exact versions in .rxp")
    restore_cmd.add_argument("manifest", type=Path)
    restore_cmd.add_argument("--Update", dest="update", action="store_true", help="explicitly select newer compatible versions")
    restore_cmd.add_argument("--Target", dest="target", help="target whose resolution is being restored")
    install_cmd = sub.add_parser("install", help="install a package and its dependencies into Packages/Installed")
    install_cmd.add_argument("package")
    install_cmd.add_argument("--Manifest", dest="manifest", type=Path, required=True)
    install_cmd.add_argument("--Version", dest="version", required=True)
    install_cmd.add_argument("--Source", dest="source", required=True, help="repository alias in the manifest")
    install_cmd.add_argument("--Target", dest="target")
    usage_cmd = sub.add_parser("package-usage", help="report installed versions and references from selected projects")
    usage_cmd.add_argument("manifests", nargs="+", type=Path)
    usage_cmd.add_argument("--InstalledRoot", dest="installed_root", type=Path, default=INSTALLED)
    quality_cmd = sub.add_parser("package-check", help="run a package's tests, memory checks and benchmarks")
    quality_cmd.add_argument("manifest", type=Path)
    quality_cmd.add_argument("--Rounds", dest="rounds", type=int, default=3)
    benchmark_cmd = sub.add_parser("benchmark", help="compare the same native scalar workload in C and Robix")
    benchmark_cmd.add_argument("--Rounds", type=int, default=7, dest="rounds")
    benchmark_cmd.add_argument("--Workload", default="Arithmetic", choices=tuple(Benchmark.WORKLOADS))
    benchmark_cmd.add_argument("--List", action="store_true")
    benchmark_cmd.add_argument("--Iterations", type=int, default=4_000_000, dest="iterations")
    compile_cmd = sub.add_parser("compile")
    compile_cmd.add_argument("source", type=Path)
    compile_cmd.add_argument("output", type=Path, nargs="?", help="defaults to Build/ next to the input")
    compile_cmd.add_argument("--Edition1Seed", dest="edition1_seed", action="store_true")
    compile_cmd.add_argument("--EntryPoint", dest="entry_point", help="native symbol for freestanding startup")
    compile_cmd.add_argument("--LinkObject", dest="link_objects", type=Path, action="append", default=[], help="link an additional native object")
    compile_cmd.add_argument("--StartupObject", type=Path, action="append", default=[], help="link a freestanding startup object first")
    compile_cmd.add_argument("--StartupAssembly", type=Path, action="append", default=[], help="assemble and link a freestanding startup source")
    compile_cmd.add_argument("--ImageFormat", choices=("Raw", "IntelHex"), help="file format for Emit Image")
    compile_cmd.add_argument("--Relocation", choices=("Auto", "Static", "PIC"))
    compile_cmd.add_argument("--PIE", choices=("Auto", "On", "Off"))
    compile_cmd.add_argument("--CodeModel", choices=("Default", "Small", "Large"))
    compile_cmd.add_argument("--WholeArchive", type=Path, action="append", default=[], help="include every member of a static archive")
    compile_cmd.add_argument("--LibraryDirectory", type=Path, action="append", default=[], help="search a native library directory")
    compile_cmd.add_argument("--LinkRobix", dest="robix_modules", type=Path, action="append", default=[],
                             help="link a precompiled Robix bitcode module")
    compile_cmd.add_argument("--LinkerScript", dest="linker_script", type=Path, help="ELF linker script")
    compile_cmd.add_argument("--LinkMap", dest="link_map", action="store_true")
    compile_cmd.add_argument("--DebugInfo", dest="debug_info", action="store_true")
    compile_cmd.add_argument("--Freestanding", dest="freestanding", action="store_true", help="emit without hosted allocation services")
    compile_cmd.add_argument("--Runtime", dest="runtime", choices=("Hosted", "Freestanding"))
    compile_cmd.add_argument("--Allocator", dest="allocator", choices=("System", "None", "External"))
    compile_cmd.add_argument("--Profile", choices=tuple(PRESETS), dest="profile")
    compile_cmd.add_argument("--Cpu", dest="cpu")
    compile_cmd.add_argument("--Features", dest="features")
    compile_cmd.add_argument("--ProcessorReport", type=Path, help="write CPU requirements and artifact hash as JSON")
    dispatch_cmd = sub.add_parser("processor-dispatch", help="select a compatible implementation at runtime")
    dispatch_cmd.add_argument("baseline", type=Path)
    dispatch_cmd.add_argument("optimized", type=Path)
    dispatch_cmd.add_argument("report", type=Path)
    dispatch_cmd.add_argument("arguments", nargs=argparse.REMAINDER)
    compile_cmd.add_argument("--Lto", action="store_true", dest="lto")
    compile_cmd.add_argument("--ProfileGenerate", action="store_true", dest="profile_generate")
    compile_cmd.add_argument("--ProfileUse", type=Path, dest="profile_use")
    compile_cmd.add_argument("--Emit", dest="emit", choices=tuple(Project.EMIT.values()), default="executable")
    check_cmd = sub.add_parser("check", help="validate a project, package or workspace .rxp")
    check_cmd.add_argument("manifest", type=Path)
    check_cmd.add_argument("--Report", dest="report", action="store_true", help="also write a disposable report under Build/Reports")
    test_cmd = sub.add_parser("test", help="verify and run selected tests")
    test_cmd.add_argument("sources", nargs="+", type=Path, help="test files, source files, directories or .rxp manifests")
    test_cmd.add_argument("--Edition1Seed", dest="edition1_seed", action="store_true")
    test_cmd.add_argument("--Function", dest="functions", action="append", default=[])
    test_cmd.add_argument("--Method", dest="methods", action="append", default=[])
    test_cmd.add_argument("--Class", dest="classes", action="append", default=[])
    test_cmd.add_argument("--Kind", dest="kinds", action="append", default=[], choices=Testing.KINDS)
    test_cmd.add_argument("--VerifyOnly", dest="verify_only", action="store_true")
    test_cmd.add_argument("--Differential", dest="differential", action="store_true")
    test_cmd.add_argument("--Timeout", dest="timeout", type=int, default=30, help="per-command timeout in seconds")
    test_cmd.add_argument("--Json", dest="json", action="store_true")
    interpret_cmd = sub.add_parser("interpret", aliases=["run-assembly"],
                                   help="run a Robix source file or reviewed standalone assembly")
    interpret_cmd.add_argument("source", type=Path)
    interpret_cmd.add_argument("--Edition1Seed", dest="edition1_seed", action="store_true")
    compile_cmd.add_argument("--AssemblySource", dest="assembly_sources", type=Path, action="append", default=[])
    interpret_cmd.add_argument("--EntryPoint", dest="entry_point", help="assembler startup symbol")
    interpret_cmd.add_argument("--LinkerScript", dest="linker_script", type=Path, help="ELF assembly linker script")
    interpret_cmd.add_argument("--Emulator", dest="emulator", help="external emulator executable")
    interpret_cmd.add_argument("--EmulatorArg", dest="emulator_args", action="append", default=[])
    interpret_cmd.add_argument("--Timeout", dest="assembly_timeout", type=int,
                               help="maximum standalone assembly execution time in seconds")
    disassemble_cmd = sub.add_parser("disassemble", help="display native machine instructions")
    disassemble_cmd.add_argument("object", type=Path)
    disassemble_cmd.add_argument("--Dialect", dest="dialect", choices=("Att", "Intel"),
                                 help="select the x64 disassembly syntax")
    debug_cmd = sub.add_parser("debug", help="inspect registers, memory and instructions using GDB")
    debug_cmd.add_argument("executable", type=Path)
    debug_cmd.add_argument("--Debugger", dest="debugger")
    debug_cmd.add_argument("--Breakpoint", dest="breakpoint")
    for command in (compile_cmd, interpret_cmd):
        command.add_argument("--ExitReport", dest="exit_report", choices=("Auto", "Always", "Never"), default="Auto",
                             help="control application exit summaries")
        command.add_argument("--ExitTime", dest="exit_time", action="store_true", help="report elapsed execution time")
        command.add_argument("--TrustedAssembly", dest="trusted_assembly", action="store_true",
                             help="trust native code and its declared memory and ownership effects")
        command.add_argument("--Target", dest="target", help="assembly target triple")
        command.add_argument("--Dialect", dest="dialect", choices=Assembly.DIALECTS, default="Gnu")
        command.add_argument("--StackBudget", dest="stack_budget", type=int, help="enforce a tracked stack budget in bytes")
        command.add_argument("--StrictGrowth", dest="strict_growth", action="store_true", help="reject unresolved memory effects")
        command.add_argument("--MemoryReport", dest="memory_report", action="store_true", help="show memory estimates")
        command.add_argument("--Script", dest="script", action="store_true", help="enable top-level executable statements")
    for command in (compile_cmd, interpret_cmd, test_cmd, publish_cmd):
        command.add_argument("--TrustPackage", dest="trusted_packages", action="append", default=[],
                             help="allow a named package to register privileged validators")
    build_cmd.add_argument("--TrustPackage", dest="trusted_packages", action="append", default=[])
    for command in (build_cmd, compile_cmd):
        command.add_argument("--TrustBuild", dest="trusted_builds", action="append", default=[], type=Path,
                             help="allow tasks and custom linker commands from this reviewed manifest")
    for command in (build_cmd, test_cmd):
        command.add_argument("--Jobs", dest="jobs", type=int, default=min(8, os.cpu_count() or 1))
        command.add_argument("--Target", dest="target")
        command.add_argument("--Profile", dest="profile", choices=tuple(PRESETS))
        command.add_argument("--NoCache", dest="no_cache", action="store_true")
    for command in (build_cmd, compile_cmd, interpret_cmd, test_cmd, restore_cmd, install_cmd, publish_cmd):
        command.add_argument("--InstalledRoot", dest="installed_root", type=Path, default=INSTALLED)
    for command in (compile_cmd, interpret_cmd, test_cmd):
        command.add_argument("--PackageRoot", dest="package_root", type=Path, help="local package repository")
    args = parser.parse_args()
    if args.command == "build":
        if args.manifest is None:
            if INSTALLATION or Layout.installed(args.build_dir):
                raise FormatError("bootstrap rebuilds require the development checkout")
            print(json.dumps(build(args.build_dir.resolve(), args.channel), indent=2))
        else:
            if args.channel:
                raise FormatError("Channel selects the bootstrap build identity")
            raise SystemExit(project_operation(args.manifest, args.build_dir.resolve(), args))
    elif args.command == "bootstrap-rollback":
        if INSTALLATION or Layout.installed(args.build_dir):
            raise FormatError("bootstrap rollback requires the development checkout")
        directory = Repository.bootstrap_output(ROOT, args.build_dir)
        print(json.dumps(Generations.rollback(directory, args.generation), indent=2))
    elif args.command == "clean":
        source = args.source.resolve()
        if not source.is_file():
            raise FormatError("Clean requires an existing source or project manifest")
        if args.cache:
            directory = source.parent / "Build"
            Layout.allow_output(args.build_dir, directory)
            cache = directory / "Cache"
            if directory.resolve() != directory or cache.resolve() != cache:
                raise FormatError("cache cleaning requires an unlinked Build/Cache directory")
            if not cache.is_dir():
                print(json.dumps({"Directory": str(cache), "RecordsRemoved": 0}))
                return
            with Project.build_guard(directory):
                print(json.dumps({"Directory": str(cache), "RecordsRemoved": Cache.clear(directory)}))
            return
        config = load(source) if source.suffix == ".rxp" else {}
        if not config and source.suffix.lower() not in Assembly.SOURCES:
            source_role(source)
        owner = Project.manifest_for(source) if source.suffix.lower() not in Assembly.SOURCES else None
        settings = load(owner) if owner else config
        target = args.target or settings.get("DefaultTarget") or tool_info("--host-target")
        if owner:
            settings = Project.platform_settings(owner, settings, target, tool_info("--version"))
        area = Layout.build_area(source.parent, config.get("Name", source.stem), target,
                                 args.profile or settings.get("NativeProfile", "Development"))
        Layout.allow_output(args.build_dir, area)
        if area.exists():
            with Project.build_guard(source.parent / "Build"):
                print(json.dumps({"Directory": str(area), "Removed": Layout.clean_area(area)}))
        else:
            print(json.dumps({"Directory": str(area), "Removed": False}))
    elif args.command == "verify":
        if INSTALLATION:
            raise FormatError("full verification requires the development checkout")
        verify(args.report)
    elif args.command == "phase1-check":
        if INSTALLATION:
            raise FormatError("Phase 1 verification requires the development checkout")
        print(json.dumps(Foundation.check(ROOT), indent=2))
    elif args.command == "robix-toolchain-layout":
        if INSTALLATION:
            raise FormatError("the Robix toolchain layout requires the development checkout")
        print(json.dumps(ToolchainSource.check_layout(ROOT), indent=2))
    elif args.command == "robix-toolchain":
        if INSTALLATION:
            raise FormatError("the Robix toolchain prototype requires the development checkout")
        raise SystemExit(run_robix_toolchain(args.role, args.source, args.build_dir.resolve(), args.Frontend))
    elif args.command == "new":
        if args.templates:
            print(json.dumps(NewProject.templates(), indent=2))
            return
        print(NewProject.create_project(args.destination, args.build_dir.resolve(), name=args.name,
                                        category=args.category, kind=args.kind, tests=not args.no_tests,
                                        assets=args.assets, tools=args.tools))
    elif args.command == "task":
        project = Project.Project(args.manifest, args.build_dir.resolve(), tool_info("--host-target"),
                                  tool_info("--version"), INSTALLED, BUILTIN)
        project.authorize_build({path.resolve() for path in args.trusted_builds})
        for name, state in project.build(1, args.no_cache, None, task=args.name).items():
            print(f"{name} {state}")
    elif args.command == "bootstrap-components":
        if INSTALLATION:
            raise FormatError("bootstrap component inventory requires the development checkout")
        print(json.dumps(Components.check(ROOT), indent=2))
    elif args.command == "specification-check":
        if INSTALLATION:
            raise FormatError("specification verification requires the development checkout")
        print(json.dumps(Specification.check(ROOT), indent=2))
    elif args.command == "toolchain-check":
        profile = NativeToolchain.POLICY if args.Policy else NativeToolchain.check(
            bootstrap=args.Bootstrap, probe=args.Probe)
        print(json.dumps(profile, indent=2))
    elif args.command == "conformance":
        result = Conformance.GROUPS if args.List else Conformance.run(ROOT, args.build_dir.resolve(), args.Suite)
        print(json.dumps(result, indent=2))
    elif args.command == "phase3-check":
        if INSTALLATION:
            raise FormatError("Phase 3 verification requires the development checkout")
        import Phase3

        print(json.dumps(Phase3.verify(ROOT, args.build_dir.resolve(), args.release.resolve(),
                                       cmake=args.CMake, architecture_only=args.ArchitectureOnly,
                                       c_flags=CFLAGS), indent=2))
    elif args.command == "phase2-check":
        if INSTALLATION:
            raise FormatError("Phase 2 verification requires the development checkout")
        report = Phase2.check_record(ROOT) if args.RecordOnly else Phase2.verify(
            ROOT, args.build_dir.resolve(), args.Criterion, c_flags=CFLAGS)
        print(json.dumps(report, indent=2))
    elif args.command == "keywords":
        raise SystemExit(subprocess.run([exe(args.build_dir.resolve(), "Seed"), "--Keywords"]).returncode)
    elif args.command == "syntax-registry":
        raise SystemExit(subprocess.run([exe(args.build_dir.resolve(), "Seed"), "--SyntaxRegistry"]).returncode)
    elif args.command == "diagnostic-registry":
        raise SystemExit(subprocess.run([exe(args.build_dir.resolve(), "Seed"), "--DiagnosticRegistry"]).returncode)
    elif args.command == "tokens":
        raise SystemExit(subprocess.run([exe(args.build_dir.resolve(), "Seed"), "--Tokens", args.source]).returncode)
    elif args.command in {"format", "documentation-comments"}:
        source, tokens = SourceTrivia.read(exe(args.build_dir.resolve(), "Seed"), args.source)
        if args.command == "documentation-comments":
            print(json.dumps(SourceTrivia.documentation(source, tokens), indent=2))
        else:
            formatted = SourceTrivia.format_source(source, tokens)
            if args.check:
                raise SystemExit(int(formatted != source))
            sys.stdout.buffer.write(formatted)
    elif args.command == "distribute":
        if INSTALLATION:
            raise FormatError("release staging requires the development checkout")
        sys.path.insert(0, str(ROOT / "Distribution"))
        from Stage import stage

        target = Targets.hosted_target(tool_info("--host-target"))
        bootstrap = args.build_dir.resolve()
        metadata = json.loads((bootstrap / "Hashes.json").read_text(encoding="utf-8")).get("release", {})
        channel = metadata.get("ReleaseChannel")
        version = Release.metadata(channel)
        default = ROOT / "Build" / "Release" / target.name / f"{version['ToolchainRelease']}-{version['ReleaseChannel']}"
        output = Repository.bootstrap_output(ROOT, args.destination or default)
        print(json.dumps(stage(output, bootstrap, BUILTIN, HERE, target, tool_info("--version"),
                               minimal=args.minimal, cross=args.cross_targets,
                               include_documentation=args.IncludeDocumentation), indent=2))
    elif args.command in {"install-toolchain", "uninstall-toolchain", "toolchain-path"}:
        if INSTALLATION:
            raise FormatError("installation maintenance requires the development checkout")
        sys.path.insert(0, str(ROOT / "Distribution"))
        from Install import install, root_path, uninstall

        root = root_path(args.Root, args.System)
        try:
            if args.command == "install-toolchain":
                install(args.release, root, update=args.Update, repair=args.Repair)
            elif args.command == "uninstall-toolchain":
                uninstall(root, remove_packages=args.RemovePackages)
            else:
                print(root / "Bin")
        except PermissionError as error:
            raise FormatError(f"installation maintenance needs write permission for {root} and its parent. "
                              f"Close running Robix tools before retrying. {error}") from error
    elif args.command == "check-distribution":
        print(json.dumps(Distribution.verify(args.directory, compatible_release=True), indent=2))
    elif args.command == "capabilities":
        host = tool_info("--host-target")
        target = Targets.identify(host)
        compatibility = Distribution.version_info(target, tool_info("--version"),
                                                  registry_version=Targets.REGISTRY_VERSION) if target else None
        print(json.dumps({"Compatibility": compatibility, **Targets.catalog(host),
                          "Packages": Packages.catalog(BUILTIN, development=INSTALLATION is None),
                          "FileRoles": {".rx": "Available", ".test.rx": "Available", ".rxp": "Available",
                                        **dict.fromkeys(DEFERRED_FRONTENDS, "Reserved")}}, indent=2))
    elif args.command == "packages":
        print(json.dumps(Packages.catalog(BUILTIN, development=INSTALLATION is None), indent=2))
    elif args.command == "verify-artifact":
        target = Targets.identify(args.Target)
        if target is None:
            raise FormatError(f"Target001: unknown native target {args.Target}")
        check_native_artifact(exe(args.build_dir.resolve(), "EmitObject"), args.artifact, target, args.Kind)
    elif args.command == "target-layout":
        target = Targets.identify(args.Target) if args.Target else Targets.hosted_target(tool_info("--host-target"))
        if target is None:
            raise FormatError(f"Target001: unknown target {args.Target}")
        emitter = exe(args.build_dir.resolve(), "EmitObject")
        if args.VerifyAgainst and not args.Input:
            raise FormatError("VerifyAgainst requires Input")
        if args.Input:
            if args.Arguments is not None:
                raise FormatError("Arguments is available with the target's built-in ABI report")
            request = [emitter, "--Layout", args.Input.resolve(strict=True), "--Target", target.name]
            if args.VerifyAgainst:
                current = json.loads(run(request, capture_output=True, text=True).stdout)
                baseline = json.loads(run([emitter, "--Layout", args.VerifyAgainst.resolve(strict=True),
                                           "--Target", target.name], capture_output=True, text=True).stdout)
                incompatible = sorted(name for name, shape in baseline["Contracts"].items()
                                      if current["Contracts"].get(name) != shape)
                if not baseline["Contracts"]:
                    raise FormatError("Layout003: the baseline contains no published layouts")
                if incompatible:
                    raise FormatError("Layout003: incompatible storage for " + ", ".join(incompatible))
                print(json.dumps(current, indent=2))
            else:
                run(request)
        else:
            arguments = tuple(part.strip() for part in args.Arguments.split(",")) if args.Arguments else ()
            print(json.dumps(Targets.storage_layout(emitter, target, arguments), indent=2))
    elif args.command == "platforms":
        triple = tool_info("--host-target")
        if args.Target:
            target = Targets.identify(args.Target)
            if not target:
                raise FormatError(f"Target001: unknown native target {args.Target}")
        else:
            target = Targets.hosted_target(triple)
        root = args.build_dir.resolve()
        record = root / (Layout.MANIFEST if Layout.installed(root) else "Hashes.json")
        metadata = json.loads(record.read_text(encoding="utf-8")) if record.is_file() else {}
        runtime = args.Runtime or target.environment
        if runtime == "Hosted" and target.environment == "Freestanding":
            raise FormatError(f"Target002: {target.name} requires a freestanding runtime")
        catalog = Targets.catalog(triple)
        selected = next(row for row in catalog["Targets"] if row["name"] == target.name)
        environment = {**catalog, "Target": selected, "LLVMTargetTriple": Targets.llvm_triple(target.name),
                       "BuildPlatform": metadata.get("BuildPlatform", metadata.get("buildPlatform")),
                       "Runtime": runtime, "Profile": args.Profile, "Profiles": list(PRESETS),
                       "Processor": Targets.processor_model(target)}
        environment["ProcessorSelection"] = Targets.processor_selection(target, args.Cpu, args.Features)
        if target.environment == "Freestanding":
            environment["CodeGeneration"] = "Available"
            environment["BootProtocol"] = "ProjectDefined"
        if args.DetectHardware:
            environment["Hardware"] = Targets.detect_hardware(root)
        print(json.dumps(environment, indent=2))
    elif args.command == "processor-dispatch":
        selected = Performance.dispatch(args.build_dir.resolve(), args.baseline, args.optimized, args.report)
        raise SystemExit(subprocess.run([selected, *args.arguments]).returncode)
    elif args.command == "publish":
        if args.versioned:
            record = versioned_publish(args.manifest, args.repository, args.build_dir.resolve(),
                                       args.installed_root, args.trusted_packages, args.signing_key)
        else:
            if args.signing_key:
                raise FormatError("SigningKey requires Versioned publishing")
            record = publish_package(args.manifest, args.repository, args.build_dir.resolve(), args.trusted_packages)
        print(json.dumps(record, indent=2))
    elif args.command == "restore":
        restored = restore_project(args.manifest, args.target or tool_info("--host-target"), args.installed_root, args.update)
        print(json.dumps(restored, indent=2))
    elif args.command == "install":
        config = load(args.manifest)
        store = PackageStore.Store(args.installed_root, BUILTIN, args.manifest, config)
        selected = store.resolve({args.package: {"Requested": args.version, "Source": args.source}},
                                 args.target or tool_info("--host-target"), {})
        for candidate, source in selected.values():
            if source != "Official":
                store.install(candidate)
        print(json.dumps(PackageStore.resolution_records(selected), indent=2))
    elif args.command == "package-usage":
        manifests = [path for manifest in args.manifests for path, _ in project_members(manifest.resolve())]
        print(json.dumps(PackageStore.usage_report(args.installed_root.resolve(), manifests), indent=2))
    elif args.command == "package-check":
        Packages.catalog(BUILTIN, development=INSTALLATION is None)
        package_quality(args.manifest, args.build_dir.resolve(), args.rounds)
    elif args.command == "benchmark":
        result = Benchmark.catalog() if args.List else Benchmark.compare(
            exe(args.build_dir.resolve(), "Seed"), args.rounds, args.iterations, args.Workload)
        print(json.dumps(result, indent=2))
    elif args.command == "check":
        config = load(args.manifest)
        report = json.dumps(Trust.redact_data(config, config), indent=2)
        if args.report:
            directory = args.manifest.parent / "Build/Reports"
            Layout.allow_output(args.build_dir, directory)
            directory.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=directory) as tmp:
                generated = Path(tmp) / "report.json"
                generated.write_text(report + "\n", encoding="utf-8")
                os.replace(generated, directory / (args.manifest.stem + ".json"))
        print(report)
    elif args.command == "test":
        raise SystemExit(test_operation(args.sources, args.build_dir.resolve(), args))
    elif args.command == "disassemble":
        Assembly.disassemble(args.object, args.dialect)
    elif args.command == "debug":
        Assembly.debug(args.executable, args.debugger, args.breakpoint)
    elif args.command in {"interpret", "run-assembly"}:
        if args.command == "run-assembly" and args.source.suffix.lower() not in Assembly.SOURCES:
            raise FormatError("standalone assembly execution requires .s or .asm")
        if args.source.suffix.lower() in Assembly.SOURCES:
            raise SystemExit(Assembly.run_assembly(args.source, trusted=args.trusted_assembly,
                target=args.target, dialect=args.dialect, entry_point=args.entry_point, emulator=args.emulator, emulator_args=args.emulator_args,
                linker_script=args.linker_script, timeout=args.assembly_timeout))
        if args.target and not Targets.same(args.target, tool_info("--host-target")):
            raise FormatError("Robix interpretation requires the current host target")
        manifest = Project.manifest_for(args.source)
        if manifest:
            host = tool_info("--host-target")
            config = load(manifest)
            if Project.runtime(Project.platform_settings(manifest, config, host, tool_info("--version")))[0]:
                raise FormatError("Freestanding projects require native execution")
            Targets.hosted_target(host, args.target or config.get("DefaultTarget"))
        if args.emulator or args.emulator_args or args.entry_point or args.linker_script or args.assembly_timeout is not None:
            raise FormatError("Emulator, EntryPoint, LinkerScript and Timeout require assembly input")
        raise SystemExit(interpret_program(args.source, args.build_dir.resolve(), args.edition1_seed, args.script,
                                           args.stack_budget, args.memory_report, args.strict_growth,
                                           args.exit_report, args.exit_time, args.trusted_packages, args.package_root,
                                           args.installed_root))
    else:
        assembly = args.source.suffix.lower() in Assembly.SOURCES
        manifest = Project.manifest_for(args.source) if not assembly else None
        settings = {}
        native_target = None
        if manifest:
            host = tool_info("--host-target")
            config = load(manifest)
            if config.get("TemplateStatus") == "Reserved":
                raise FormatError(f"{manifest}: reserved Bedrock scaffold requires platform configuration before building")
            if args.source.suffix == ".rxp" and not config.get("Entry") and config.get("Artifact"):
                raise FormatError("use build with this manifest to compile its artifact graph")
            selected = Targets.identify(args.target or config.get("DefaultTarget", host))
            settings = Project.platform_settings(manifest, config, selected.triple if selected else host,
                                                 tool_info("--version"), host=host)
            if (settings.get("Linker") or settings.get("LinkArgument") or settings.get("StartupAssembly")) and manifest not in {
                    path.resolve() for path in args.trusted_builds}:
                raise FormatError(f"{manifest}: --TrustBuild is required for custom linker settings")
        if args.runtime:
            settings["Runtime"] = args.runtime
        freestanding, allocator = Project.runtime(settings, args.freestanding, args.allocator)
        if not assembly:
            selected = args.target or (config.get("DefaultTarget") if manifest else None)
            native_target = Targets.compilation_target(tool_info("--host-target"), selected, freestanding=freestanding)
        output = args.output
        options = NativeOptions(args.profile or settings.get("NativeProfile", "Development"),
                                args.cpu or settings.get("Cpu", "Generic"), args.lto or setting_flag(settings, "Lto"),
                                args.profile_generate, args.profile_use, args.features or settings.get("ProcessorFeatures", ""),
                                args.Relocation or settings.get("Relocation", "Auto"),
                                args.PIE or (settings.get("PIE", "Auto") if args.emit in {"executable", "raw", "image"} else "Auto"),
                                args.CodeModel or settings.get("CodeModel", "Default"))
        if args.ProcessorReport and assembly:
            raise FormatError("ProcessorReport requires a Robix input")
        area = None
        if output is None:
            if args.source.suffix.lower() not in Assembly.SOURCES:
                entry(args.source)
            triple = (args.target or Assembly.host_target()) if assembly else (native_target or Targets.hosted_target(
                tool_info("--host-target"), args.target)).triple
            selected_target = Targets.identify(triple)
            suffix = (Targets.artifact_suffix(args.emit, selected_target, freestanding=freestanding) if selected_target
                      else Project.suffix(args.emit))
            name = config["Name"] if args.source.suffix == ".rxp" else args.source.stem
            area = Layout.build_area(args.source.parent, name, triple, options.profile)
            output = Layout.artifact_output(area, args.emit, name + suffix)
            Layout.allow_output(args.build_dir, output)
            output.parent.mkdir(parents=True, exist_ok=True)
        root = manifest.parent if manifest else Path.cwd()
        executable_image = args.emit in {"executable", "raw", "image"}
        linked = executable_image or args.emit == "shared"
        link_objects = args.link_objects + ([root / path for path in settings.get("LinkObject", [])] if linked else [])
        linker_script = args.linker_script or (root / settings["LinkerScript"]
                                               if executable_image and "LinkerScript" in settings else None)
        if args.ProcessorReport:
            native_target = native_target or Targets.hosted_target(tool_info("--host-target"), args.target)
            processor = Targets.processor_selection(native_target, options.cpu, options.features)
            if options.cpu == "Native":
                processor["DetectedHardware"] = Targets.detect_hardware(args.build_dir.resolve())
            report = args.ProcessorReport.resolve()
            Layout.allow_output(args.build_dir, report)
            if report.suffix != ".json" or report == output.resolve() or report.exists():
                raise FormatError("ProcessorReport requires an unused .json destination")
        compile_program(args.source, output.absolute(), args.build_dir.resolve(), args.edition1_seed, args.emit, args.script, freestanding,
                        args.stack_budget, args.memory_report, args.strict_growth,
                        args.entry_point or (settings.get("EntryPoint") if executable_image else None), linker_script, link_objects,
                        args.assembly_sources, args.trusted_assembly or bool(settings.get("StartupAssembly")),
                        args.target, args.dialect, options,
                        args.exit_report, args.exit_time, args.trusted_packages, args.package_root, args.installed_root,
                        link_arguments=settings.get("LinkArgument", []) if linked else (), allocator=allocator, native_target=native_target,
                        platform_flags=Targets.linker_options(native_target, root, settings) if native_target else (),
                        debug_info=args.debug_info or setting_flag(settings, "DebugInfo"),
                        link_map=args.link_map or setting_flag(settings, "LinkMap"), generated_area=area,
                        robix_modules=args.robix_modules, library_directories=args.LibraryDirectory,
                        startup_objects=[*args.StartupObject, *(Project.inside(root, name, "StartupObject")
                                                               for name in settings.get("StartupObject", ()))],
                        startup_assembly=[*args.StartupAssembly, *(Project.inside(root, name, "StartupAssembly")
                                                                   for name in settings.get("StartupAssembly", ())
                                                                   if executable_image)],
                        image_format=args.ImageFormat or (settings.get("ImageFormat", "Raw") if args.emit == "image" else "Raw"),
                        whole_archives=[*args.WholeArchive, *(Project.inside(root, name, "WholeArchive")
                                                             for name in settings.get("WholeArchive", ()))])
        if args.ProcessorReport:
            Project.atomic_json(report, {"Target": native_target.name, "Artifact": output.name, "Kind": args.emit,
                                        "Sha256": digest(output), **processor})


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        print(Trust.redact(str(error)), file=sys.stderr)
        raise SystemExit(1)
    except subprocess.CalledProcessError as error:
        print(Trust.redact(f"{Path(error.cmd[0]).name} failed with exit status {error.returncode}"), file=sys.stderr)
        raise SystemExit(1)
