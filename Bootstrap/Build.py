"""Build and verify the native Robix bootstrap.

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
from dataclasses import replace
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

from Formats import FormatError, Parser, entry, load, source_role
import Assembly
import Benchmark
import Distribution
import Encoding
import Foundation
import Layout
import Packages
import PackageStore
import Project
import Specification
import SourceTrivia
import Testing
import Targets
import Trust
from Performance import NativeOptions, PRESETS

HERE = Path(__file__).resolve().parent
INSTALLATION = HERE.parents[1] if HERE.name == "Toolchain" and Layout.installed(HERE.parents[1]) else None
ROOT = INSTALLATION or HERE.parent
INSTALLED = ROOT / "Packages/Installed"
BUILTIN = ROOT / "Packages/Builtin"
UNITS = [ROOT / "Packages/Builtin/BootstrapText.rx", ROOT / "Source/SelfHost/Compiler.rx"]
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


def lower(source, directory, includes=()):
    ir = directory / "module.ll"
    run(["clang", *CFLAGS, *includes, "-x", "c", "-", "-S", "-emit-llvm", "-o", ir], input=source)
    return ir


def native(ir, output, build, work):
    obj = work / "module.o"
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


def build(directory):
    directory.mkdir(parents=True, exist_ok=True)
    flags = ([str(Path(tool_info("--libdir")) / "LLVM-C.lib")] if WINDOWS else
             shlex.split(tool_info("--link-shared", "--ldflags", "--libs", "--system-libs")))
    run(["clang", HERE / "EmitObject.c", "-I", tool_info("--includedir"), *flags,
         *LINK, "-o", exe(directory, "EmitObject")])
    run(["clang++", "-std=c++17", "-O2", ROOT / "Source/Robixc.cpp", *LINK,
         "-o", exe(directory, "Seed")])
    # Feeding bytes on stdin avoids embedding checkout/build paths in IR.
    source = b"\n".join(unit.read_bytes() for unit in UNITS)
    unit = directory / "Compiler.rx"
    unit.write_bytes(source)
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        work = Path(tmp)
        host_ir = lower((HERE / "Host.c").read_bytes(), work, ["-I", ROOT / "Source"])
        run([exe(directory, "EmitObject"), host_ir, directory / "Host.o"])
        # Keep runtime helpers in interpreter-supported IR. Optimizing these C
        # helpers can introduce freeze and vector operations unsupported by lli.
        interpreter_host = lower((HERE / "Host.c").read_bytes(), work, ["-I", ROOT / "Source", "-O0"])
        (directory / "Host.ll").write_bytes(interpreter_host.read_bytes())
        interpreter_ir = lower((HERE / "InterpreterMemory.c").read_bytes(), work, ["-I", ROOT / "Source", "-O0"])
        (directory / "InterpreterMemory.ll").write_bytes(interpreter_ir.read_bytes())
        ir = work / "module.ll"
        # These tracked bootstrap units use the smaller Stage2 grammar and call the bundled C host.
        run([exe(directory, "Seed"), "--TrustBootstrap", unit, ir])
        frontend = exe(directory, "Stage1")
        native(ir, frontend, directory, work)
        for name in ["Stage2", "SelfHost"]:
            generated = translate(frontend, source)
            (directory / (name + ".c")).write_bytes(generated)
            frontend = exe(directory, name)
            native(lower(generated, work), frontend, directory, work)
    for name in ("Robix", "Robixc"):
        compiler_tool = ["-DROBIX_COMPILER_TOOL"] if name == "Robixc" else []
        run(["clang++", "-std=c++17", "-O2", *compiler_tool, ROOT / "Source/ToolDriver.cpp",
             *LINK, "-o", exe(directory, name)])
    standard = directory / "Packages" / "Robix"
    standard.mkdir(parents=True, exist_ok=True)
    for package in sorted((ROOT / "Packages/Builtin/Robix").glob("*.rx")):
        shutil.copyfile(package, standard / package.name)
    artifacts = ["Compiler.rx", "Stage2.c", "SelfHost.c", "Host.ll", "Host.o", "InterpreterMemory.ll"]
    artifacts += [name + EXT for name in ("Seed", "EmitObject", "Stage1", "Stage2", "SelfHost", "Robix", "Robixc")]
    artifacts += [path.relative_to(directory).as_posix() for path in sorted(standard.glob("*.rx"))
                  if (ROOT / "Packages/Builtin/Robix" / path.name).is_file()]
    hashes = {name: digest(directory / name) for name in artifacts}
    if hashes["Stage2.c"] != hashes["SelfHost.c"] or hashes["Stage2" + EXT] != hashes["SelfHost" + EXT]:
        raise RuntimeError("self-compilation failed to reach a native fixed point")
    manifest = {"llvm": tool_info("--version"), "target": tool_info("--host-target"), "sha256": hashes}
    (directory / "Hashes.json").write_text(json.dumps(manifest, indent=2) + "\n")
    return manifest


def program_ir(source, build_dir, work, seed, library=False, script=False, freestanding=False,
               stack_budget=None, memory_report=False, strict_growth=False, warn_raw_exit=False,
               exit_settings=0, trusted_packages=(), package_root=None, installed=INSTALLED, respect_project=True,
               allocator=None, source_files=()):
    manifest = Project.manifest_for(source) if respect_project else None
    if manifest:
        config = load(manifest)
        source_files = [manifest.parent / value for value in config.get("Source", [])]
        host = tool_info("--host-target")
        settings = Project.platform_settings(manifest, config, host, tool_info("--version"))
        allocator = allocator or settings.get("Allocator")
        locked = Project.required_packages(manifest, config, host, installed, BUILTIN)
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
    ir = work / "module.ll"
    run([exe(build_dir, "Seed"), *(["--Library"] if library else []), *(["--Script"] if script else []),
         *(["--Freestanding"] if freestanding else []),
         *(["--AllocatorMode", allocator] if allocator else []),
         *(["--MemoryReport"] if memory_report else []),
         *(["--StrictGrowth"] if strict_growth else []),
         *(["--StackBudget", str(stack_budget)] if stack_budget is not None else []),
         *(["--PackageRoot", package_root.resolve()] if package_root is not None else []),
         *(["--WarnRawExit"] if warn_raw_exit else []),
         *(["--ExitSettings", str(exit_settings)] if exit_settings else []),
         *(arg for name in trusted_packages for arg in ("--TrustPackage", name)),
         *(arg for file in source_files for arg in ("--SourceFile", file.resolve())), source, ir])
    return ir

def interpret_ir(ir, work, runtime, host=None):
    if b"; robix.native.hardware" in ir.read_bytes().splitlines():
        raise FormatError("hardware operations require native execution")
    linked = work / "program.bc"
    modules = [ir, host] if host else [ir]
    run(["llvm-link", "--only-needed", *modules, "-o", linked])
    textual = work / "interpreter.ll"
    run(["llvm-dis", linked, "-o", textual])
    data = textual.read_bytes()
    # The LLVM interpreter executes one thread and has no TLS support.
    for name in [b"robix.cleanup.head", b"robix.growth.used"]:
        data = data.replace(b"@" + name + b" = internal thread_local global",
                            b"@" + name + b" = internal global")
    replacements = {b"llvm.trap": b"rx_interpreter_trap"}
    if WINDOWS:
        replacements.update({b"malloc": b"rx_interpreter_malloc", b"free": b"rx_interpreter_free"})
    # Rewrite both calls and stored function pointers, preserving string literals.
    names = b"|".join(re.escape(name) for name in replacements)
    symbols = re.compile(rb'"(?:[^"\\]|\\.)*"|@(' + names + rb')(?![A-Za-z0-9_.$-])')
    textual.write_bytes(symbols.sub(lambda m: b"@" + replacements[m[1]] if m[1] else m[0], data))
    run(["llvm-link", "--only-needed", textual, runtime, "-o", linked])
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

    def lower_literal(match):
        prefix, indent, name, layout, fields, tail = match.groups()
        instructions = []
        operand = b"poison"
        for index, field in enumerate(fields.split(b",")):
            field = field.strip()
            if not re.fullmatch(rb"(?:i[0-9]+|float|double|ptr) (?:poison|undef|null|true|false|[0-9.eExXa-fA-F+-]+|@[-A-Za-z0-9_.$]+)", field):
                return match[0]
            if field.rsplit(b" ", 1)[-1] in (b"poison", b"undef"):
                continue
            temporary = name + b".$literal." + str(index).encode()
            instructions.append(b"%s%s = insertvalue %s %s, %s, %d" %
                                (indent, temporary, layout, operand, field, index))
            operand = temporary
        instructions.append(b"%s%s = insertvalue %s %s, %s" % (indent, name, layout, operand, tail))
        return prefix + b"\n".join(instructions)

    textual.write_bytes(re.sub(
        rb"(^|\n)([ \t]+)(%[-A-Za-z0-9_.$]+) = insertvalue (%[-A-Za-z0-9_.$]+) \{ ([^{}\r\n]+) \}, ([^\r\n]+)",
        lower_literal, data))
    return subprocess.run(["lli", "--force-interpreter", textual]).returncode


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
                    platform_flags=(), source_files=()):
    Layout.allow_output(build_dir, output)
    if options is None:
        manifest_profile = load(source).get("NativeProfile") if source.suffix == ".rxp" else None
        options = NativeOptions(profile=manifest_profile or "Development")
    options.validate(emit, freestanding)
    if source.suffix.lower() in Assembly.SOURCES:
        if options != NativeOptions():
            raise FormatError("Robix optimization options require Robix source")
        if emit not in {"object", "executable"} or link_objects or assembly_sources:
            raise FormatError("standalone assembly supports object or executable output")
        Assembly.assemble(source, output, emit=emit, target=target, dialect=dialect,
                          trusted=trusted_assembly, entry_point=entry_point, linker_script=linker_script)
        return
    if native_target is None:
        native_target = Targets.hosted_target(tool_info("--host-target"), target)
    windows = native_target.system == "Windows"
    linked_image = emit in {"executable", "raw"}
    if emit == "raw" and not freestanding:
        raise FormatError("raw output requires a Freestanding Runtime")
    if assembly_sources and (emit != "executable" or not trusted_assembly):
        raise FormatError("AssemblySource requires executable output and --TrustedAssembly")
    if link_objects and (emit not in {"executable", "shared", "raw"} or any(
            not x.is_file() or x.suffix.lower() not in {".o", ".obj", ".a", ".lib"} for x in link_objects)):
        raise FormatError("LinkObject requires existing files and executable, shared or raw output")
    if link_arguments and emit not in {"executable", "shared", "raw"}:
        raise FormatError("LinkArgument requires executable, shared or raw output")
    if entry_point and (not freestanding or not linked_image or
                        not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.$]*", entry_point)):
        raise FormatError("EntryPoint requires a valid symbol and freestanding executable output")
    if freestanding and linked_image and not entry_point:
        raise FormatError("freestanding executable output requires --EntryPoint")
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
               "assembly": {".s", ".asm"}, "static": {".a", ".lib"},
               "shared": {".dll", ".so", ".dylib"}}
    if output.suffix.lower() in protected or output.suffix.lower() not in formats[emit]:
        raise FormatError(f"{output}: invalid destination for {emit} output")
    if respect_project and emit != "assembly":
        selected = Testing.selection([source])
        if source.suffix == ".rxp":
            selected = [item for item in selected if item[0].subject in {None, entry(source).resolve()}]
        prebuild_tests(selected, build_dir, installed, trusted_packages, package_root=package_root)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        ir = program_ir(source, build_dir, work, seed, library=emit != "executable" or bool(entry_point), script=script, freestanding=freestanding,
                        stack_budget=stack_budget, memory_report=memory_report,
                        strict_growth=strict_growth or options.profile == "RealTime",
                        warn_raw_exit=emit == "executable" and not freestanding,
                        exit_settings={"Auto": 0, "Always": 1, "Never": 2}[exit_report] | (4 if exit_time else 0),
                        trusted_packages=trusted_packages, package_root=package_root, installed=installed,
                        respect_project=respect_project, allocator=allocator, source_files=source_files)
        run(["opt", "-passes=verify", "-disable-output", ir])
        declared_libraries = re.findall(rb"(?m)^; robix\.native\.library ([A-Za-z0-9][A-Za-z0-9._-]*\.(?:a|lib))\r?$",
                                        ir.read_bytes())
        source_directory = entry(source).parent if source.suffix == ".rxp" else source.parent
        native_libraries = [source_directory / name.decode("ascii") for name in declared_libraries]
        if b"; robix.packages" in ir.read_bytes().splitlines():
            pruned = work / "pruned.ll"
            run(["opt", "-passes=globaldce", "-S", ir, "-o", pruned])
            ir = pruned
        if options.profile == "RealTime" and b"; robix.heap.allocate" in ir.read_bytes():
            raise FormatError("RealTime profile requires allocation-free Robix code")
        additional = [*link_objects, *native_libraries]
        if assembly_sources:
            contracts = set(re.findall(rb"(?m)^; robix\.assembly\.contract ([^\r\n]+)\r?$", ir.read_bytes()))
            if not contracts:
                raise FormatError("linked assembly requires a Robix AssemblyContract")
            for index, asm in enumerate(assembly_sources):
                addition = work / f"assembly{index}.o"
                Assembly.assemble(asm, addition, trusted=True, dialect=dialect)
                symbols = subprocess.check_output(["llvm-nm", "--format=posix", "--extern-only",
                                                   "--defined-only", addition])
                exports = {line.split()[0] for line in symbols.splitlines() if line.split()}
                if not exports or not exports <= contracts:
                    raise FormatError(f"{asm}: every exported assembly symbol requires an AssemblyContract")
                additional.append(addition)
        ir = options.optimize(ir, work)
        result = work / ("artifact" + output.suffix)
        custom_linker = any(flag.startswith(("-fuse-ld=", "--ld-path=")) for flag in platform_flags)
        base_link_flags = [] if custom_linker else LINK
        if linked_image:
            obj = work / "module.o"
            run(options.object_command(exe(build_dir, "EmitObject"), ir, obj))
            link_flags = options.linker_flags(base_link_flags)
            objects = [obj, *(path.resolve() for path in additional)]
            if freestanding:
                link_flags += ["-nostdlib"]
                if windows:
                    link_flags += [f"-Wl,/entry:{entry_point}", "-Wl,/subsystem:console", "-Wl,/nodefaultlib"]
                    if emit == "raw":
                        link_flags += ["-Wl,/fixed"]
                else:
                    link_flags += ["-static", "-Xlinker", "-e", "-Xlinker", entry_point]
                    if emit == "raw":
                        link_flags += ["-no-pie", "-Wl,--build-id=none"]
            else:
                objects.append(Layout.support(build_dir, "Host.o"))
            if linker_script:
                link_flags += ["-Xlinker", "-T", "-Xlinker", linker_script.resolve()]
            image = work / ("image.exe" if windows else "image.elf") if emit == "raw" else result
            run(["clang", *objects, *link_flags, *platform_flags, *link_arguments, "-o", image])
            if emit == "raw":
                Targets.raw_image(image, result, windows)
        elif emit == "assembly":
            run(["llc", *options.assembly_flags(), "-filetype=asm", ir, "-o", result])
        else:
            obj = work / "module.o"
            run(options.object_command(exe(build_dir, "EmitObject"), ir, obj))
            if emit == "object":
                shutil.copyfile(obj, result)
            elif emit == "static":
                run(["llvm-ar", "rcs", result, obj])
            else:
                exports = []
                if windows:
                    defined = subprocess.check_output(["llvm-nm", "--format=posix", "--extern-only",
                                                       "--defined-only", obj], text=True)
                    exports = ["-Wl,/export:" + line.split()[0] for line in defined.splitlines()
                               if len(line.split()) >= 2 and line.split()[1] == "T"]
                run(["clang", "-shared", obj, *additional, Layout.support(build_dir, "Host.o"), *base_link_flags, *platform_flags, *exports,
                     *link_arguments, "-o", result])
        os.replace(result, output)


def verify(report=None):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        first = root / "first"
        expected = build(first)
        independent = build(root / "independent")
        for artifact, checksum in expected["sha256"].items():
            if independent["sha256"][artifact] != checksum:
                raise RuntimeError("independent clean builds differ for " + artifact)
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
        run([sys.executable, "-B", ROOT / "Tests/InteractiveSyntax.py", first, root / "InteractiveSyntax"])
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
            if colored.count("\x1b[") < len(name) * 2 or "\x1b" in plain or name + " Edition 1" not in plain:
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
    def dependency_values(spec):
        return " ".join(f"{field} = {quote(spec[field])};"
                        for field in ("Requested", "Resolved", "Integrity", "Source") if field in spec)
    for dep_name, dep in sorted(config.get("Dependency", {}).items()):
        lines.append(f"  Dependency {quote(dep_name)} {{ {dependency_values(dep)}")
        for target, spec in sorted(dep.get("Target", {}).items()):
            lines.append(f"    Target {quote(target)} {{ {dependency_values(spec)} }}")
        lines.append("  }")
    lines.append("}")
    candidate = PackageStore.bundle(name, version, data, ("\n".join(lines) + "\n").encode())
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


def compile_artifact(project, job, source, links, package_root, trusted):
    config = {**project.settings, **job.config}
    emit = Project.EMIT[job.config["Emit"]]
    options = NativeOptions(project.profile or config.get("NativeProfile", "Development"),
                            config.get("Cpu", "Generic"),
                            setting_flag(config if emit == "executable" else job.config, "Lto"))
    objects = (*project.sources(job)[1:], *links)
    arguments = (project.settings.get("LinkArgument", []) if emit in {"executable", "shared", "raw"} else []) + job.config.get("LinkArgument", [])
    budget = stack_budget_value(config["StackBudget"]) if "StackBudget" in config else None
    freestanding, allocator = Project.runtime(config)
    compile_program(source, job.output, project.build_dir, True, emit=emit, options=options,
                    freestanding=freestanding, allocator=allocator, entry_point=config.get("EntryPoint"),
                    linker_script=project.root / config["LinkerScript"] if "LinkerScript" in config else None,
                    link_objects=objects, link_arguments=arguments, stack_budget=budget,
                    strict_growth=config.get("GrowthPolicy") == "Strict", exit_report="Never",
                    trusted_packages=trusted, package_root=package_root, respect_project=False,
                    native_target=project.native_target,
                    source_files=[project.root / name for name in config.get("Source", [])],
                    platform_flags=Targets.linker_options(project.native_target, project.root, config))


def prebuild_tests(selected, build_dir, installed, trusted, jobs=1, no_cache=False, package_root=None):
    selected = [entry for entry in selected if not entry[0].static]
    if not selected:
        return
    runner = Testing.Runner(build_dir, installed, BUILTIN, tool_info("--host-target"), tool_info("--version"),
                            trusted, package_root, jobs, no_cache)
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
                                 before, test_inputs)
        for name, outcome in outcomes.items():
            print(f"{project.manifest.stem}/{name} {outcome}")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--BuildDir", dest="build_dir", type=Path, default=INSTALLATION or ROOT / "Build/Bootstrap")
    sub = parser.add_subparsers(dest="command", required=True)
    build_cmd = sub.add_parser("build")
    build_cmd.add_argument("manifest", type=Path, nargs="?", help="build a project instead of the bootstrap")
    verify_cmd = sub.add_parser("verify")
    sub.add_parser("phase1-check", help="check the Phase 1 acceptance record and Phase 2 handoff")
    sub.add_parser("specification-check", help="check the editioned EBNF and conformance examples")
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
    distribute_cmd.add_argument("destination", type=Path)
    distribution_check = sub.add_parser("check-distribution", help="verify the installed layout and immutable file hashes")
    distribution_check.add_argument("directory", type=Path)
    sub.add_parser("capabilities", help="show language, ABI, platform and package availability")
    sub.add_parser("packages", help="list the standard package domains and available capabilities")
    sub.add_parser("platforms", help="show the toolchain host and hosted target catalog")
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
    quality_cmd = sub.add_parser("package-check", help="run a package's tests, memory checks and benchmarks")
    quality_cmd.add_argument("manifest", type=Path)
    quality_cmd.add_argument("--Rounds", dest="rounds", type=int, default=3)
    benchmark_cmd = sub.add_parser("benchmark", help="compare the same native scalar workload in C and Robix")
    benchmark_cmd.add_argument("--Rounds", type=int, default=7, dest="rounds")
    benchmark_cmd.add_argument("--Iterations", type=int, default=4_000_000, dest="iterations")
    compile_cmd = sub.add_parser("compile")
    compile_cmd.add_argument("source", type=Path)
    compile_cmd.add_argument("output", type=Path, nargs="?", help="defaults to Build/ next to the input")
    compile_cmd.add_argument("--Edition1Seed", dest="edition1_seed", action="store_true")
    compile_cmd.add_argument("--EntryPoint", dest="entry_point", help="native symbol for freestanding startup")
    compile_cmd.add_argument("--LinkObject", dest="link_objects", type=Path, action="append", default=[], help="link an additional native object")
    compile_cmd.add_argument("--LinkerScript", dest="linker_script", type=Path, help="ELF linker script")
    compile_cmd.add_argument("--Freestanding", dest="freestanding", action="store_true", help="emit without hosted allocation services")
    compile_cmd.add_argument("--Runtime", dest="runtime", choices=("Hosted", "Freestanding"))
    compile_cmd.add_argument("--Allocator", dest="allocator", choices=("System", "None", "External"))
    compile_cmd.add_argument("--Profile", choices=tuple(PRESETS), dest="profile")
    compile_cmd.add_argument("--Cpu", choices=("Generic", "Native"), dest="cpu")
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
    interpret_cmd = sub.add_parser("interpret", help="run a Robix source file using the LLVM interpreter")
    interpret_cmd.add_argument("source", type=Path)
    interpret_cmd.add_argument("--Edition1Seed", dest="edition1_seed", action="store_true")
    compile_cmd.add_argument("--AssemblySource", dest="assembly_sources", type=Path, action="append", default=[])
    interpret_cmd.add_argument("--EntryPoint", dest="entry_point", help="assembler startup symbol")
    interpret_cmd.add_argument("--LinkerScript", dest="linker_script", type=Path, help="ELF assembly linker script")
    interpret_cmd.add_argument("--Emulator", dest="emulator", help="external user-mode emulator executable")
    interpret_cmd.add_argument("--EmulatorArg", dest="emulator_args", action="append", default=[])
    disassemble_cmd = sub.add_parser("disassemble", help="display native machine instructions")
    disassemble_cmd.add_argument("object", type=Path)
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
        command.add_argument("--Dialect", dest="dialect", choices=("Gnu", "Masm"), default="Gnu")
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
            print(json.dumps(build(args.build_dir.resolve()), indent=2))
        else:
            raise SystemExit(project_operation(args.manifest, args.build_dir.resolve(), args))
    elif args.command == "verify":
        if INSTALLATION:
            raise FormatError("full verification requires the development checkout")
        verify(args.report)
    elif args.command == "phase1-check":
        print(json.dumps(Foundation.check(ROOT), indent=2))
    elif args.command == "specification-check":
        print(json.dumps(Specification.check(ROOT), indent=2))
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
        target = Targets.hosted_target(tool_info("--host-target"))
        print(json.dumps(Distribution.stage(args.destination, args.build_dir.resolve(), BUILTIN, HERE,
                                            target, tool_info("--version")), indent=2))
    elif args.command == "check-distribution":
        print(json.dumps(Distribution.verify(args.directory), indent=2))
    elif args.command == "capabilities":
        host = tool_info("--host-target")
        target = Targets.identify(host)
        compatibility = Distribution.version_info(target, tool_info("--version")) if target else None
        print(json.dumps({"Compatibility": compatibility, **Targets.catalog(host), "Packages": Packages.catalog(BUILTIN),
                          "FileRoles": {".rx": "Available", ".test.rx": "Available", ".rxp": "Available",
                                        ".rxu": "Reserved", ".rx3d": "Reserved"}}, indent=2))
    elif args.command == "packages":
        print(json.dumps(Packages.catalog(ROOT / "Packages/Builtin"), indent=2))
    elif args.command == "platforms":
        print(json.dumps({**Targets.catalog(tool_info("--host-target")), "Profiles": list(PRESETS)}, indent=2))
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
    elif args.command == "package-check":
        Packages.catalog(ROOT / "Packages/Builtin")
        package_quality(args.manifest, args.build_dir.resolve(), args.rounds)
    elif args.command == "benchmark":
        print(json.dumps(Benchmark.compare(exe(args.build_dir.resolve(), "Seed"), args.rounds, args.iterations), indent=2))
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
        Assembly.disassemble(args.object)
    elif args.command == "debug":
        Assembly.debug(args.executable, args.debugger, args.breakpoint)
    elif args.command == "interpret":
        if args.source.suffix.lower() in Assembly.SOURCES:
            raise SystemExit(Assembly.run_assembly(args.source, trusted=args.trusted_assembly,
                target=args.target, dialect=args.dialect, entry_point=args.entry_point, emulator=args.emulator, emulator_args=args.emulator_args,
                linker_script=args.linker_script))
        if args.target and not Targets.same(args.target, tool_info("--host-target")):
            raise FormatError("Robix interpretation requires the current host target")
        manifest = Project.manifest_for(args.source)
        if manifest:
            host = tool_info("--host-target")
            config = load(manifest)
            Targets.hosted_target(host, args.target or config.get("DefaultTarget"))
            if Project.runtime(Project.platform_settings(manifest, config, host, tool_info("--version")))[0]:
                raise FormatError("Freestanding projects require native execution")
        if args.emulator or args.emulator_args or args.entry_point or args.linker_script:
            raise FormatError("Emulator, EntryPoint and LinkerScript require assembly input")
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
            native_target = Targets.hosted_target(host, args.target or config.get("DefaultTarget"))
            if args.source.suffix == ".rxp" and not config.get("Entry") and config.get("Artifact"):
                raise FormatError("use build with this manifest to compile its artifact graph")
            settings = Project.platform_settings(manifest, config, host, tool_info("--version"))
            if (settings.get("Linker") or settings.get("LinkArgument")) and manifest not in {
                    path.resolve() for path in args.trusted_builds}:
                raise FormatError(f"{manifest}: --TrustBuild is required for custom linker settings")
        if args.runtime:
            settings["Runtime"] = args.runtime
        freestanding, allocator = Project.runtime(settings, args.freestanding, args.allocator)
        output = args.output
        if output is None:
            if args.source.suffix.lower() not in Assembly.SOURCES:
                entry(args.source)
            suffix = Project.suffix(args.emit)
            triple = (args.target or Assembly.host_target()) if assembly else (native_target or Targets.hosted_target(
                tool_info("--host-target"), args.target)).triple
            if assembly and args.target:
                pe_coff = "windows" in triple or "mingw" in triple
                suffix = {"executable": ".exe" if pe_coff else ".elf",
                          "object": ".obj" if pe_coff else ".o"}.get(args.emit, suffix)
            output = args.source.parent / "Build" / Targets.artifact_name(args.source.stem, triple, suffix)
            Layout.allow_output(args.build_dir, output)
            output.parent.mkdir(parents=True, exist_ok=True)
        options = NativeOptions(args.profile or settings.get("NativeProfile", "Development"),
                                args.cpu or settings.get("Cpu", "Generic"), args.lto or setting_flag(settings, "Lto"),
                                args.profile_generate, args.profile_use)
        root = manifest.parent if manifest else Path.cwd()
        link_objects = args.link_objects + [root / path for path in settings.get("LinkObject", [])]
        linker_script = args.linker_script or (root / settings["LinkerScript"] if "LinkerScript" in settings else None)
        compile_program(args.source, output.absolute(), args.build_dir.resolve(), args.edition1_seed, args.emit, args.script, freestanding,
                        args.stack_budget, args.memory_report, args.strict_growth, args.entry_point or settings.get("EntryPoint"), linker_script, link_objects,
                        args.assembly_sources, args.trusted_assembly, args.target, args.dialect, options,
                        args.exit_report, args.exit_time, args.trusted_packages, args.package_root, args.installed_root,
                        link_arguments=settings.get("LinkArgument", []), allocator=allocator, native_target=native_target,
                        platform_flags=Targets.linker_options(native_target, root, settings) if native_target else ())


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        print(Trust.redact(str(error)), file=sys.stderr)
        raise SystemExit(1)
    except subprocess.CalledProcessError as error:
        print(Trust.redact(f"{Path(error.cmd[0]).name} failed with exit status {error.returncode}"), file=sys.stderr)
        raise SystemExit(1)
