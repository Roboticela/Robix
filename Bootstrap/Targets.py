"""Standard target descriptors, hosted selection and platform-specific tooling."""
from dataclasses import asdict, dataclass
import json
from pathlib import Path
import os
import platform
import re
import shutil
import struct
import subprocess
import sysconfig
import tempfile


@dataclass(frozen=True)
class LibraryFormat:
    role: str
    format: str
    suffix: str


@dataclass(frozen=True)
class Target:
    name: str
    triple: str
    system: str
    architecture: str
    abi: str
    status: str
    instruction_set: str
    object_format: str
    machine_id: int
    environment: str
    pointer_width: int
    endianness: str
    executable_format: str
    library_formats: tuple[LibraryFormat, ...]
    debug_information: tuple[str, ...]
    planned_debug_information: tuple[str, ...]
    processor_baseline: tuple[str, ...]
    processor_extensions: tuple[str, ...]
    runtime_requirements: tuple[str, ...]
    linker_requirements: tuple[str, ...]
    installation_support: tuple[str, ...]


REGISTRY_VERSION = 2
LEGACY_TARGET_NAMES = ("WindowsX64", "LinuxX64", "WindowsARM64", "LinuxARM64")
ARCHITECTURE_ALIASES = {"amd64": "x86_64", "arm64": "aarch64"}

ARCHITECTURES = {"amd64": "X64", "x86_64": "X64", "arm64": "ARM64", "aarch64": "ARM64",
                 "x86": "X86", "i386": "X86", "i686": "X86", "win32": "X86"}


def triple_key(value):
    if not re.fullmatch(r"[A-Za-z0-9_]+(?:-[A-Za-z0-9_.]+){2,3}", value):
        return None
    parts = value.lower().split("-")
    architecture = ARCHITECTURE_ALIASES.get(parts[0], parts[0])
    system, environment = parts[-2:]
    if architecture == "aarch64" and parts[1:] == ["none", "unknown", "elf"]:
        system = "none"
    if re.fullmatch(r"msvc[0-9]+(?:\.[0-9]+)*", environment):
        environment = "msvc"
    return architecture, system, environment


def register_targets(*targets):
    registry = {}
    names = set()
    triples = set()
    for target in targets:
        if not re.fullmatch(r"[A-Z][A-Za-z0-9]*", target.name):
            raise ValueError(f"target identifier must use PascalCase: {target.name}")
        triple = triple_key(target.triple)
        folded = target.name.casefold()
        if triple is None or folded in names or triple in triples:
            raise ValueError(f"invalid or duplicate target: {target.name} ({target.triple})")
        if (target.status not in {"Initial", "Planned"} or
                target.environment not in {"Hosted", "Freestanding"} or target.pointer_width not in {32, 64} or
                target.endianness not in {"Little", "Big"} or
                not 0 < target.machine_id < 65536 or
                len({library.role for library in target.library_formats}) != len(target.library_formats)):
            raise ValueError(f"invalid target descriptor: {target.name}")
        registry[target.name] = target
        names.add(folded)
        triples.add(triple)
    return registry


X64 = dict(architecture="X64", instruction_set="X86_64", pointer_width=64, endianness="Little",
           processor_baseline=("SSE2",), processor_extensions=("AVX", "AVX2"))
ARM64 = dict(architecture="ARM64", instruction_set="AArch64", pointer_width=64, endianness="Little",
             processor_baseline=("A64",), processor_extensions=("FP", "AdvSIMD", "CRC", "LSE"))
WINDOWS = dict(system="Windows", abi="MSVC", environment="Hosted", object_format="COFF", executable_format="PE32+",
               library_formats=(LibraryFormat("Static", "COFFArchive", ".lib"),
                                LibraryFormat("Import", "COFFImportLibrary", ".lib"),
                                LibraryFormat("Shared", "PEDLL", ".dll")),
               debug_information=("DWARF",), planned_debug_information=("CodeView", "PDB"),
               runtime_requirements=("RobixRuntime", "WindowsCRT"), linker_requirements=("lld-link", "link"),
               installation_support=("TargetIdentity", "RuntimeArchive", "RuntimeIR", "ExternalWindowsSDK"))
STATIC_ELF = LibraryFormat("Static", "ELFArchive", ".a")
LINUX = dict(system="Linux", abi="GNU", environment="Hosted", object_format="ELF", executable_format="ELF64",
             library_formats=(STATIC_ELF, LibraryFormat("Shared", "ELFSharedObject", ".so")),
             debug_information=("DWARF",), planned_debug_information=(),
             runtime_requirements=("RobixRuntime", "Glibc"), linker_requirements=("GNU ld", "ld.lld"),
             installation_support=("TargetIdentity", "RuntimeArchive", "RuntimeIR", "ExternalLinuxSysroot"))
BARE_METAL = dict(system="BareMetal", environment="Freestanding", object_format="ELF", executable_format="ELF64",
                  library_formats=(STATIC_ELF,), debug_information=("DWARF",), planned_debug_information=(),
                  runtime_requirements=("ExplicitEntryPoint", "TargetStartup"), linker_requirements=("ld.lld",),
                  installation_support=("TargetIdentity", "ProjectStartup", "ProjectMemoryLayout"))


TARGETS = register_targets(
    Target("WindowsX64", "x86_64-pc-windows-msvc", status="Initial", machine_id=0x8664, **WINDOWS, **X64),
    Target("WindowsARM64", "aarch64-pc-windows-msvc", status="Planned", machine_id=0xAA64, **WINDOWS, **ARM64),
    Target("LinuxX64", "x86_64-unknown-linux-gnu", status="Initial", machine_id=62, **LINUX, **X64),
    Target("LinuxARM64", "aarch64-unknown-linux-gnu", status="Planned", machine_id=183, **LINUX, **ARM64),
    Target("BareMetalX64", "x86_64-unknown-none-elf", abi="SysV", status="Planned", machine_id=62, **BARE_METAL, **X64),
    Target("BareMetalARM64", "aarch64-none-elf", abi="AAPCS64", status="Planned", machine_id=183, **BARE_METAL, **ARM64),
)


@dataclass(frozen=True)
class Host:
    system: str
    architecture: str
    process_architecture: str

    @property
    def platform(self):
        return TARGETS.get(self.system + self.architecture)


@dataclass(frozen=True)
class RegisterBank:
    category: str
    registers: tuple[str, ...]
    width_bits: int
    access_widths_bits: tuple[int, ...]
    feature: str | None = None


@dataclass(frozen=True)
class ProcessorModel:
    architecture: str
    instruction_sets: tuple[str, ...]
    registers: tuple[RegisterBank, ...]
    status_flags: tuple[str, ...]
    baseline_features: tuple[str, ...]
    optional_features: tuple[str, ...]
    addressing_modes: tuple[str, ...]
    instruction_alignment_bytes: int
    instruction_size_bytes: tuple[int, int]
    aligned_atomic_widths_bits: tuple[int, ...]
    atomic_operations: tuple[str, ...]
    atomic_read_modify_write: str
    doubleword_compare_exchange_feature: str
    memory_ordering: str
    inline_assembly: str


def register_series(prefix, count, first=0):
    return tuple(f"{prefix}{number}" for number in range(first, count))


PROCESSOR_MODELS = {
    "X64": ProcessorModel(
        architecture="X64",
        instruction_sets=("X86_64",),
        registers=(
            RegisterBank("Integer", ("RAX", "RBX", "RCX", "RDX", "RSI", "RDI", "RBP", *register_series("R", 16, 8)),
                         64, (8, 16, 32, 64)),
            RegisterBank("FloatingPoint", register_series("ST", 8), 80, (80,), "X87"),
            RegisterBank("FloatingPoint", register_series("XMM", 16), 128, (32, 64), "SSE2"),
            RegisterBank("Vector", register_series("XMM", 16), 128, (128,), "SSE2"),
            RegisterBank("Vector", register_series("YMM", 16), 256, (128, 256), "AVX"),
            RegisterBank("Vector", register_series("ZMM", 32), 512, (128, 256, 512), "AVX512F"),
            RegisterBank("InstructionPointer", ("RIP",), 64, (64,)),
            RegisterBank("StackPointer", ("RSP",), 64, (64,)),
            RegisterBank("Status", ("RFLAGS",), 64, (64,)),
        ),
        status_flags=("CF", "PF", "AF", "ZF", "SF", "OF"),
        baseline_features=("X87", *X64["processor_baseline"]),
        optional_features=(*X64["processor_extensions"], "AVX512F", "CX16"),
        addressing_modes=("BaseIndexScaleDisplacement", "InstructionPointerRelative"),
        instruction_alignment_bytes=1,
        instruction_size_bytes=(1, 15),
        aligned_atomic_widths_bits=(8, 16, 32, 64),
        atomic_operations=("Load", "Store", "Exchange", "CompareExchange", "FetchAdd"),
        atomic_read_modify_write="LockedInstructions",
        doubleword_compare_exchange_feature="CX16",
        memory_ordering="TotalStoreOrder",
        inline_assembly="RestrictedX64",
    ),
    "ARM64": ProcessorModel(
        architecture="ARM64",
        instruction_sets=("A64",),
        registers=(
            RegisterBank("Integer", (*register_series("X", 31), "XZR"), 64, (32, 64)),
            RegisterBank("FloatingPoint", register_series("V", 32), 128, (16, 32, 64), "FP"),
            RegisterBank("Vector", register_series("V", 32), 128, (64, 128), "AdvSIMD"),
            RegisterBank("InstructionPointer", ("PC",), 64, (64,)),
            RegisterBank("StackPointer", ("SP",), 64, (32, 64)),
            RegisterBank("Status", ("NZCV",), 4, (4,)),
        ),
        status_flags=("N", "Z", "C", "V"),
        baseline_features=ARM64["processor_baseline"],
        optional_features=(*ARM64["processor_extensions"], "SVE"),
        addressing_modes=("BaseImmediate", "BaseRegisterOffset", "PCRelative"),
        instruction_alignment_bytes=4,
        instruction_size_bytes=(4, 4),
        aligned_atomic_widths_bits=(8, 16, 32, 64),
        atomic_operations=("Load", "Store", "Exchange", "CompareExchange", "FetchAdd"),
        atomic_read_modify_write="ExclusiveLoadStore",
        doubleword_compare_exchange_feature="LSE",
        memory_ordering="WeaklyOrdered",
        inline_assembly="Unavailable",
    ),
}


LLVM_PROCESSOR_FEATURES = {"AVX": "avx", "AVX2": "avx2", "AVX512F": "avx512f", "CX16": "cx16",
                           "FP": "fp-armv8", "AdvSIMD": "neon", "CRC": "crc", "LSE": "lse", "SVE": "sve"}

# The selected CPU and feature policy is shared with the native emitter.
CPU_PROFILES = {
    "X64": {"Generic": "generic", "x86-64": "x86-64", "x86-64-v2": "x86-64-v2", "haswell": "haswell"},
    "ARM64": {"Generic": "generic", "cortex-a53": "cortex-a53", "cortex-a72": "cortex-a72"},
}
FEATURE_PREREQUISITES = {"AVX2": ("AVX",), "AVX512F": ("AVX", "AVX2"), "AdvSIMD": ("FP",), "SVE": ("FP", "AdvSIMD")}


def feature_settings(target, specification):
    from Formats import FormatError

    model = PROCESSOR_MODELS.get(target.architecture)
    allowed = model.optional_features if model else ()
    result = {}
    for flag in specification.split(",") if specification else ():
        name = flag[1:]
        if not flag or flag[0] not in "+-" or name not in allowed or name in result:
            raise FormatError(f"Target004: invalid or unsupported processor feature {flag!r} for {target.name}")
        result[name] = flag[0] == "+"
    if target.architecture == "ARM64" and any(result.get(name) is False for name in ("FP", "AdvSIMD")):
        raise FormatError("Target004: AArch64 Robix ABI requires floating point and AdvSIMD")
    for name, enabled in tuple(result.items()):
        if enabled:
            for dependency in FEATURE_PREREQUISITES.get(name, ()):
                if result.get(dependency) is False:
                    raise FormatError(f"Target004: {name} requires {dependency}")
                result.setdefault(dependency, True)
    return result


def processor_selection(target, cpu="Generic", specification=""):
    from Formats import FormatError

    if cpu not in CPU_PROFILES.get(target.architecture, {}) and cpu != "Native":
        raise FormatError(f"Target004: unsupported CPU {cpu} for {target.name}")
    host = host_identity()
    if cpu == "Native" and (target != host.platform or host.process_architecture != host.architecture):
        raise FormatError("Target004: Native CPU cannot be used for cross-compilation")
    if specification and cpu != "Generic":
        raise FormatError("Target004: explicit feature overrides require the Generic CPU")
    settings = feature_settings(target, specification)
    baseline = set(PROCESSOR_MODELS[target.architecture].baseline_features)
    if target.architecture == "ARM64":
        baseline.update(("FP", "AdvSIMD"))
    return {"Cpu": cpu, "Portability": "HostOptimized" if cpu == "Native" else
            "Portable" if cpu == "Generic" and not any(settings.values()) else "TargetSpecific",
            "EnabledFeatures": sorted(baseline | {name for name, enabled in settings.items() if enabled}),
            "RequiredFeatures": sorted(name for name, enabled in settings.items() if enabled),
            "DisabledFeatures": sorted(name for name, enabled in settings.items() if not enabled)}


def processor_model(target):
    model = PROCESSOR_MODELS.get(target.architecture)
    if model is None:
        return None
    return {**asdict(model), "privileged_instructions": "ExternalAssemblyOnly",
            "portable_operations": {"explicit_hardware_permission": True, "atomic_ordering": "Declared"}}


def detect_hardware(build_dir):
    from Formats import FormatError
    import Layout

    host = host_identity()
    model = PROCESSOR_MODELS.get(host.architecture)
    if not host.platform or not model or host.architecture != host.process_architecture:
        raise FormatError("Host001: processor detection requires a matching native host process")
    helper = Layout.tool(build_dir, "EmitObject")
    if not helper.is_file():
        raise FormatError("processor detection requires the native EmitObject helper")
    result = subprocess.run([helper, "--TargetInfo", "Default", "Native", "--Target", host.platform.name],
                            capture_output=True, text=True, timeout=30, check=True)
    report = json.loads(result.stdout)
    if not isinstance(report, dict) or any(not isinstance(report.get(field), str)
                                           for field in ("TargetTriple", "Cpu", "Features")):
        raise FormatError("Host001: invalid LLVM processor report")
    if not same(report["TargetTriple"], host.platform.triple):
        raise FormatError("Host001: LLVM processor report does not match the native host")
    features = {feature[1:] for feature in report["Features"].split(",") if feature.startswith("+")}
    return {"Host": host.platform.name, "Architecture": host.architecture, "Cpu": report["Cpu"],
            "Extensions": {name: LLVM_PROCESSOR_FEATURES[name] in features for name in model.optional_features}}


def host_identity():
    system = platform.system()
    machine = platform.machine().lower()
    native = ARCHITECTURES.get(machine, machine or "Unknown")
    process = native
    if os.name == "nt":
        from ctypes import POINTER, WinDLL, byref, wintypes

        kernel = WinDLL("kernel32", use_last_error=True)
        query = getattr(kernel, "IsWow64Process2", None)
        if query:
            kernel.GetCurrentProcess.restype = wintypes.HANDLE
            query.argtypes = (wintypes.HANDLE, POINTER(wintypes.USHORT), POINTER(wintypes.USHORT))
            query.restype = wintypes.BOOL
            process_machine, native_machine = wintypes.USHORT(), wintypes.USHORT()
            if query(kernel.GetCurrentProcess(), byref(process_machine), byref(native_machine)):
                architecture = {0x8664: "X64", 0xAA64: "ARM64", 0x014C: "X86"}
                native = architecture.get(native_machine.value, "Unknown")
                process = architecture.get(process_machine.value or native_machine.value, "Unknown")
                return Host(system, native, process)
        configured = sysconfig.get_platform().lower().removeprefix("win-")
        process = ARCHITECTURES.get(configured, configured or "Unknown")
    elif struct.calcsize("P") == 4 and native == "X64":
        process = "X86"
    return Host(system, native, process)


def identify(value):
    if value in TARGETS:
        return TARGETS[value]
    key = triple_key(value)
    return next((target for target in TARGETS.values() if key is not None and triple_key(target.triple) == key), None)


def llvm_triple(value):
    from Formats import FormatError

    target = identify(value)
    if target is None:
        raise FormatError(f"Target003: unavailable LLVM target {value}")
    if target.triple.count("-") == 2:
        architecture, system, environment = target.triple.split("-")
        return f"{architecture}-unknown-{system}-{environment}"
    return target.triple


def storage_layout(emitter, target):
    """Read target ABI sizes and alignments from LLVM, including pointer address spaces."""
    types = {"Ptr": "ptr", "PtrSpace1": "ptr addrspace(1)", "Bool": "i1", "Char": "i32",
             **{f"Int{bits}": f"i{bits}" for bits in (8, 16, 32, 64, 128)},
             "Float16": "half", "Float32": "float", "Float64": "double",
             "ISize": f"i{target.pointer_width}", "USize": f"i{target.pointer_width}"}
    with tempfile.TemporaryDirectory(prefix="RobixLayout-") as directory:
        source = Path(directory) / "Types.ll"
        source.write_text("".join(f"@{name} = external global {llvm}\n" for name, llvm in types.items()), encoding="ascii")
        output = subprocess.check_output([emitter, "--Layout", source, "--Target", target.name], text=True)
    report = json.loads(output)
    rows = dict(zip(types, report["Types"], strict=True))
    if (rows["Ptr"]["Size"] * 8 != target.pointer_width or report["Endianness"] != target.endianness):
        from Formats import FormatError
        raise FormatError(f"Layout001: LLVM layout conflicts with target descriptor {target.name}")
    for bits in (8, 16, 32, 64, 128):
        rows[f"UInt{bits}"] = rows[f"Int{bits}"]
    for alias, name in (("Int", "Int32"), ("UInt", "UInt32"), ("Byte", "UInt8")):
        rows[alias] = rows[name]
    return {"Target": target.name, "Endianness": report["Endianness"], "MaximumExplicitAlignment": 4096,
            "Types": rows, "ReservedPrimitives": ["Int128", "UInt128", "Float16"]}


def describe(target, host):
    availability = "Planned" if target.status == "Planned" else "Operational" if target == host else "HostOnly"
    record = {key: list(value) if isinstance(value, tuple) else value for key, value in asdict(target).items()}
    return {**record, "availability": availability}


def catalog(host):
    actual = host_identity()
    compatible = actual.platform if actual.architecture == actual.process_architecture and actual.platform and (
        same(actual.platform.triple, host)) else None
    return {"RegistryVersion": REGISTRY_VERSION, "HostTriple": host,
            "Host": describe(actual.platform, compatible) if actual.platform else None,
            "HostIdentity": asdict(actual),
            "Targets": [describe(target, compatible) for target in TARGETS.values()]}


def same(left, right):
    return left == right or (identify(left) is not None and identify(left) == identify(right))


def override(options, triple):
    target = identify(triple)
    defaults = options.get(target.name, {}) if target else {}
    return {**defaults, **options.get(triple, {})}


def artifact_name(stem, triple, suffix):
    target = identify(triple)
    if not target and not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", triple):
        from Formats import FormatError
        raise FormatError("Target must be a target triple")
    return f"{stem}-{target.name if target else triple}{suffix}"


def artifact_suffix(kind, target, *, freestanding=False):
    from Formats import FormatError

    if kind in {"static", "shared"}:
        library = next((row for row in target.library_formats if row.role.lower() == kind), None)
        if library is None:
            raise FormatError(f"{target.name} does not define {kind} libraries")
        return library.suffix
    return {
        "executable": ".exe" if target.executable_format == "PE32+" else
                      ".elf" if freestanding or target.environment == "Freestanding" else "",
        "object": ".obj" if target.object_format == "COFF" else ".o",
        "ir": ".ll", "bitcode": ".bc",
        "assembly": ".s", "raw": ".bin", "image": ".img", "map": ".map",
    }[kind]


def package_artifact_name(package, target, role, module=None):
    from Formats import FormatError

    if (not re.fullmatch(r"[A-Z][A-Za-z0-9]*(?:\.[A-Z][A-Za-z0-9]*)+", package) or
            (module is not None and not re.fullmatch(r"[A-Z][A-Za-z0-9]*", module)) or
            (module is not None and role != "Object")):
        raise FormatError("package artifacts require a qualified PascalCase package and optional object module")
    target = identify(target)
    if target is None or role not in {"Object", "Static", "Import", "Shared"}:
        raise FormatError("package artifacts require a known target and native role")
    if role == "Import" and not any(library.role == "Import" for library in target.library_formats):
        raise FormatError("Import libraries use the Windows COFF format")
    suffix = (f".{role}.lib" if target.object_format == "COFF" and role in {"Static", "Import"}
              else artifact_suffix(role.lower(), target))
    return ".".join([package, *([module] if module else []), target.name]) + suffix


def hosted_target(host, requested=None):
    from Formats import FormatError

    actual = host_identity()
    if (not actual.platform or actual.platform.status != "Initial" or actual.platform.environment != "Hosted" or
            actual.architecture != actual.process_architecture):
        raise FormatError(f"Host001: unsupported host {actual.system}/{actual.architecture} "
                          f"with {actual.process_architecture} process architecture")
    if not same(actual.platform.triple, host):
        raise FormatError(f"Host001: LLVM host target {host} is incompatible with {actual.platform.name}")
    target = identify(requested) if requested else actual.platform
    if not target:
        raise FormatError(f"Target001: unknown native target {requested}")
    if target.environment == "Freestanding":
        raise FormatError(f"Target002: {target.name} is a freestanding target; Robix code generation is planned")
    if target != actual.platform:
        reason = "hosted cross-compilation is planned" if target.status == "Planned" else "hosted cross-compilation is unsupported"
        raise FormatError(f"Target002: {target.name} requires a matching host; {reason} from {actual.platform.name}")
    clang_host = subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()
    if not same(clang_host, host):
        raise FormatError(f"Host001: clang target {clang_host} is incompatible with LLVM host target {host}")
    return target


def linker_options(target, root, settings):
    from Formats import FormatError

    flags = ["--target=" + target.triple]
    linker = settings.get("Linker")
    if linker:
        path = root / linker
        resolved = path.resolve() if path.is_file() else shutil.which(linker)
        if not resolved:
            raise FormatError(f"linker does not exist: {linker}")
        if target.system == "Windows":
            resolved = Path(resolved)
            driver = {"lld-link": "lld", "link": "link"}.get(resolved.stem.casefold())
            if driver is None:
                raise FormatError(f"{target.name} requires lld-link or the MSVC linker")
            flags += ["-fuse-ld=" + driver, "-B" + str(resolved.parent), "-Wl,/Brepro"]
        else:
            flags += ["--ld-path=" + str(resolved)]
    sysroot = settings.get("Sysroot")
    if sysroot:
        path = (root / sysroot).resolve()
        if target.system != "Linux" or not path.is_dir():
            raise FormatError("Sysroot requires an existing Linux target sysroot directory")
        from TargetSupport import object_machine
        multiarch = target.triple.replace("-unknown-", "-")
        libraries = [path / location for location in (f"lib/{multiarch}", f"usr/lib/{multiarch}", "lib", "usr/lib")]
        if not any(directory.is_dir() for directory in libraries):
            raise FormatError(f"Sysroot {path} does not contain Linux target library directories")
        startup = [directory / name for directory in libraries for name in ("crt1.o", "Scrt1.o")]
        if any(not object_machine(file.read_bytes(), target) for file in startup if file.is_file()):
            raise FormatError(f"Sysroot {path} contains incompatible startup objects for {target.name}")
        flags += ["--sysroot=" + str(path)]
    sdk = settings.get("Sdk")
    if sdk:
        path = (root / sdk).resolve()
        if target.system != "Windows" or not path.is_dir():
            raise FormatError("Sdk requires an existing Windows SDK directory")
        arch = target.architecture.lower()
        versions = sorted((path / "Lib").glob("*"))
        libraries = [version for version in versions if all((version / part / arch / name).is_file()
                     for part, name in (("um", "kernel32.lib"), ("ucrt", "ucrt.lib")))]
        if not libraries:
            raise FormatError(f"Sdk {path} lacks {target.name} import libraries")
        flags += ["-L" + str(libraries[-1] / part / arch) for part in ("um", "ucrt")]
    for folder in settings.get("LibraryDirectory", []):
        path = (root / folder).resolve()
        if not path.is_dir():
            raise FormatError(f"missing LibraryDirectory {path}")
        flags.append("-L" + str(path))
    return flags


def raw_image(image, output, windows):
    data = image.read_bytes()
    if not windows:
        if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", data, 16)[0] != 2:
            raise ValueError("raw image input must be a linked ELF64 executable")
        headers, = struct.unpack_from("<Q", data, 32)
        stride, count = struct.unpack_from("<HH", data, 54)
        if any(struct.unpack_from("<I", data, headers + stride * index)[0] in {2, 3} for index in range(count)):
            raise ValueError("raw image cannot require a dynamic loader")
        subprocess.run(["llvm-objcopy", "-O", "binary", image, output], check=True)
        return
    # LLVM's COFF objcopy retains the PE headers even with -O binary.
    pe, = struct.unpack_from("<I", data, 0x3c)
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("raw image input must be a linked PE image")
    count, = struct.unpack_from("<H", data, pe + 6)
    optional_size, = struct.unpack_from("<H", data, pe + 20)
    optional = pe + 24
    section = optional + optional_size
    imports, = struct.unpack_from("<I", data, optional + 120)
    if imports:
        raise ValueError("raw image cannot depend on Windows DLL imports")
    segments = []
    for index in range(count):
        offset = section + 40 * index
        size, address, stored, start = struct.unpack_from("<IIII", data, offset + 8)
        flags, = struct.unpack_from("<I", data, offset + 36)
        if stored and flags & 0x60 and not flags & 0x02000000:
            segments.append((address, data[start:start + min(size, stored)]))
    if not segments:
        raise ValueError("raw image has no initialized loadable PE sections")
    base = min(address for address, _ in segments)
    with output.open("wb") as stream:
        for address, payload in sorted(segments):
            stream.seek(address - base)
            stream.write(payload)
