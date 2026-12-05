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


def c_abi_types(target):
    """Map the selected target's default C scalar ABI to LLVM storage types."""
    windows = target.abi == "MSVC"
    arm = target.architecture == "ARM64"
    types = {
        "Int": ("i32", "Int32"),
        "UInt": ("i32", "UInt32"),
        "Long": ("i32", "Int32") if windows else ("i64", "Int64"),
        "ULong": ("i32", "UInt32") if windows else ("i64", "UInt64"),
        "Pointer": ("ptr", "Ptr"),
        "Char": ("i8", "UInt8" if arm and not windows else "Int8"),
        "SignedChar": ("i8", "Int8"),
        "UnsignedChar": ("i8", "UInt8"),
        "Bool": ("i1", "Bool"),
        "Size": (f"i{target.pointer_width}", "USize"),
        "PtrDiff": (f"i{target.pointer_width}", "ISize"),
        "WChar": ("i16", "UInt16") if windows else ("i32", "UInt32" if arm else "Int32"),
        "LongDouble": ("double", "Float64") if windows else ("fp128" if arm else "x86_fp80", None),
        "Short": ("i16", "Int16"),
        "UShort": ("i16", "UInt16"),
        "LongLong": ("i64", "Int64"),
        "ULongLong": ("i64", "UInt64"),
    }
    return types


def windows_x64_call(arguments):
    """Describe fixed scalar calls in the Microsoft x64 ABI."""
    integer_registers = ("RCX", "RDX", "R8", "R9")
    float_registers = ("XMM0", "XMM1", "XMM2", "XMM3")
    locations = []
    home_bytes, slot_bytes, return_address_bytes = 32, 8, 8
    for index, kind in enumerate(arguments):
        if kind not in {"Integer", "Pointer", "Float32", "Float64"}:
            from Formats import FormatError
            raise FormatError("Native003: Windows x64 scalar arguments use Integer, Pointer, Float32 or Float64")
        location = {"Position": index + 1, "Kind": kind}
        if index < len(integer_registers):
            registers = float_registers if kind.startswith("Float") else integer_registers
            location["Register"] = registers[index]
            location["HomeOffset"] = return_address_bytes + index * slot_bytes
        else:
            location["EntryOffset"] = return_address_bytes + home_bytes + (index - len(integer_registers)) * slot_bytes
        locations.append(location)
    return {
        "Name": "Win64", "Arguments": locations, "StackAlignment": 16, "HomeBytes": home_bytes,
        "ReturnRegisters": {"Integer": "RAX", "Pointer": "RAX", "Float32": "XMM0", "Float64": "XMM0"},
        "CallerSaved": ["RAX", "RCX", "RDX", "R8", "R9", "R10", "R11", *(f"XMM{i}" for i in range(6))],
        "CalleeSaved": ["RBX", "RBP", "RDI", "RSI", "RSP", "R12", "R13", "R14", "R15",
                        *(f"XMM{i}" for i in range(6, 16))],
    }


def linux_x64_call(arguments):
    """Describe fixed scalar and vector argument locations in System V AMD64."""
    integer_registers = iter(("RDI", "RSI", "RDX", "RCX", "R8", "R9"))
    vector_registers = iter(range(8))
    widths = {"Float32": 4, "Float64": 8, "Vector128": 16, "Vector256": 32, "Vector512": 64}
    locations = []
    stack = 0
    alignment = 16
    for index, kind in enumerate(arguments):
        location = {"Position": index + 1, "Kind": kind}
        if kind in {"Integer", "Pointer"}:
            register = next(integer_registers, None)
            size = 8
        elif kind in widths:
            slot = next(vector_registers, None)
            size = max(8, widths[kind])
            prefix = {32: "YMM", 64: "ZMM"}.get(size, "XMM")
            register = f"{prefix}{slot}" if slot is not None else None
        else:
            from Formats import FormatError
            raise FormatError(f"Native003: unsupported System V AMD64 argument kind {kind}")
        if register is None:
            stack = (stack + size - 1) & -size
            location["EntryOffset"] = 8 + stack
            stack += size
            alignment = max(alignment, size)
        else:
            location["Register"] = register
        locations.append(location)
    return {
        "Name": "SysV64", "Arguments": locations, "StackAlignment": alignment, "HomeBytes": 0,
        "HostedRedZoneBytes": 128,
        "ReturnRegisters": {"Integer": "RAX", "Pointer": "RAX", "Float32": "XMM0", "Float64": "XMM0",
                            "Vector128": "XMM0", "Vector256": "YMM0", "Vector512": "ZMM0"},
        "CallerSaved": ["RAX", "RCX", "RDX", "RSI", "RDI", "R8", "R9", "R10", "R11",
                        *(f"XMM{i}" for i in range(16))],
        "CalleeSaved": ["RBX", "RBP", "RSP", "R12", "R13", "R14", "R15"],
    }


def aarch64_call(target, arguments):
    """Describe fixed scalar and short-vector arguments in the selected AArch64 ABI."""
    windows = target.system == "Windows"
    banks = {"Integer": 0, "Simd": 0}
    widths = {"Float32": ("S", 4), "Float64": ("D", 8), "Vector64": ("D", 8), "Vector128": ("Q", 16)}
    locations = []
    stack = 0
    for index, kind in enumerate(arguments):
        if kind in {"Integer", "Pointer"}:
            bank, prefix, size = "Integer", "X", 8
        elif kind in widths:
            bank = "Simd"
            prefix, size = widths[kind]
        else:
            from Formats import FormatError
            raise FormatError(f"Native003: unsupported {target.name} argument kind {kind}")
        slot = banks[bank]
        location = {"Position": index + 1, "Kind": kind}
        if slot < 8:
            location["Register"] = f"{prefix}{slot}"
            banks[bank] += 1
        else:
            alignment = max(8, size)
            stack = (stack + alignment - 1) & -alignment
            location["EntryOffset"] = stack
            stack += alignment
        locations.append(location)
    return {
        "Name": "WindowsARM64" if windows else "AAPCS64", "Arguments": locations, "StackAlignment": 16, "HomeBytes": 0,
        "ReturnRegisters": {"Integer": "X0", "Pointer": "X0", "Float32": "S0", "Float64": "D0",
                            "Vector64": "D0", "Vector128": "Q0"},
        "CallerSaved": [*(f"X{i}" for i in range(18 if windows else 19)),
                        *(f"V{i}" for i in (*range(8), *range(16, 32)))],
        "CalleeSaved": [*(f"X{i}" for i in range(19, 30)), "SP", *(f"D{i}" for i in range(8, 16))],
        "Reserved": {"X18": "Platform", "X30": "LinkRegister"} if windows else {"X30": "LinkRegister"},
        "RequiredFeatures": ["FP", "AdvSIMD"],
        "OptionalFeatures": list(target.processor_extensions),
    }


def storage_layout(emitter, target, arguments=()):
    """Read target ABI sizes and alignments from LLVM, including pointer address spaces."""
    types = {"Ptr": "ptr", "PtrSpace1": "ptr addrspace(1)", "Bool": "i1", "Char": "i32",
             **{f"Int{bits}": f"i{bits}" for bits in (8, 16, 32, 64, 128)},
             "Float16": "half", "Float32": "float", "Float64": "double",
             "ISize": f"i{target.pointer_width}", "USize": f"i{target.pointer_width}"}
    c_types = c_abi_types(target)
    types.update({f"C{name}": storage for name, (storage, _) in c_types.items()})
    with tempfile.TemporaryDirectory(prefix="RobixLayout-") as directory:
        source = Path(directory) / "Types.ll"
        source.write_text("".join(f"@{name} = external global {llvm}\n" for name, llvm in types.items()), encoding="ascii")
        output = subprocess.check_output([emitter, "--Layout", source, "--Target", target.name], text=True)
    report = json.loads(output)
    rows = dict(zip(types, report["Types"], strict=True))
    pointer_types = {"0": "Ptr", "1": "PtrSpace1"}
    if (any(rows[name]["Size"] * 8 != target.pointer_width for name in pointer_types.values()) or
            report["Endianness"] != target.endianness):
        from Formats import FormatError
        raise FormatError(f"Layout001: LLVM layout conflicts with target descriptor {target.name}")
    for bits in (8, 16, 32, 64, 128):
        rows[f"UInt{bits}"] = rows[f"Int{bits}"]
    for alias, name in (("Int", "Int32"), ("UInt", "UInt32"), ("Byte", "UInt8")):
        rows[alias] = rows[name]
    c_layout = {name: {**rows.pop(f"C{name}"), "LLVMType": storage, "RobixType": robix}
                for name, (storage, robix) in c_types.items()}
    stack = {"Growth": "Down", "CallAlignment": 16, "HomeBytes": 32 if target.name == "WindowsX64" else 0,
             "HostedRedZoneBytes": 128 if target.name == "LinuxX64" else 0,
             "DebugFramePointer": "RBP" if target.architecture == "X64" else "X29",
             "HostedStackProbe": "Chkstk" if target.system == "Windows" else "None",
             "RuntimeStackLimit": "Platform" if target.environment == "Hosted" else "Startup"}
    layout = {"Target": target.name, "Endianness": report["Endianness"], "MaximumExplicitAlignment": 4096,
            "Stack": stack,
            "Atomics": {"LockFreeWidths": [8, 16, 32, 64], "AddressSpace": 0, "NaturalAlignment": True},
            "AddressSpaces": {space: {**rows[name], "Width": target.pointer_width, "NullBits": 0,
                                      "RequiresHardware": space != "0"} for space, name in pointer_types.items()},
            "Types": rows, "ReservedPrimitives": ["Int128", "UInt128", "Float16"],
            "CAbi": {"DataModel": "LLP64" if target.abi == "MSVC" else "LP64",
                     "BoolExtension": "Zero" if target.architecture == "X64" else "None",
                     "Enum": "ExplicitUnderlyingType", "Types": c_layout}}
    if target.name == "WindowsX64":
        layout["CallingConvention"] = windows_x64_call(arguments)
    elif target.name == "LinuxX64":
        layout["CallingConvention"] = linux_x64_call(arguments)
    elif target.name in {"WindowsARM64", "LinuxARM64"}:
        layout["CallingConvention"] = aarch64_call(target, arguments)
    elif arguments:
        from Formats import FormatError
        raise FormatError(f"Native003: argument classification is unavailable for {target.name}")
    return layout


def describe(target, host):
    availability = "Operational" if target == host else "Planned" if target.status == "Planned" else "HostOnly"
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


def managed_library_exports(symbol_table):
    for line in symbol_table.splitlines():
        columns = line.split()
        if len(columns) < 2 or columns[1] != "T":
            continue
        symbol = columns[0]
        if re.fullmatch(r"(?:Robix\.[A-Za-z0-9_.$]+|[A-Za-z][A-Za-z0-9_.]*\.\$pkg\$[A-Za-z0-9_.$]+)", symbol):
            yield symbol


def check_library_soname(path, expected):
    from Formats import FormatError

    report = subprocess.check_output(["llvm-readobj", "--dynamic-table", path], text=True)
    names = re.findall(r"(?m)^\s*0x[0-9a-fA-F]+\s+SONAME\s+Library soname: \[([^\]\r\n]+)\]\s*$", report)
    if names != [expected]:
        found = ", ".join(names) or "no SONAME"
        raise FormatError(f"Native006: {path.name} declares {found}, expected ELF SONAME {expected}")


def elf_shared_filename(name):
    return re.search(r"\.so(?:\.(?:0|[1-9][0-9]*))*$", name) is not None


def windows_import_loaders(path):
    report = subprocess.check_output(["llvm-readobj", "--coff-imports", path], text=True)
    return {name.casefold() for name in re.findall(
        r"(?mi)^File: ([A-Za-z0-9_.-]+\.dll)\r?\nFormat: COFF-import-file", report)}


def shared_runtime_abis(path, windows):
    command = (["llvm-readobj", "--coff-exports"] if windows else
               ["llvm-nm", "--dynamic", "--defined-only", "--format=posix"])
    report = subprocess.check_output([*command, path], text=True)
    marker = (r"(?m)^\s*Name: rx_RobixRuntimeAbiV([0-9]{1,9})$" if windows else
              r"(?m)^rx_RobixRuntimeAbiV([0-9]{1,9})\s+[A-Za-z]\s+")
    return {int(version) for version in re.findall(marker, report)}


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


def library_search_paths(roots, target):
    from Formats import FormatError

    searched = []
    for root in roots:
        root = Path(root).resolve()
        if not root.is_dir():
            raise FormatError(f"missing LibraryDirectory {root}")
        specific = root / target.name
        searched.extend(path for path in (specific, root) if path.is_dir())
    return list(dict.fromkeys(searched))


def find_native_archive(source, filename, target, directories):
    from Formats import FormatError

    for directory in library_search_paths((Path(source).absolute().parent, *directories), target):
        candidate = directory / filename
        if candidate.is_file() and not candidate.is_symlink():
            return candidate
    raise FormatError(f"Native006: native archive is unavailable: {filename}")


def hosted_target(host, requested=None):
    from Formats import FormatError

    actual = host_identity()
    if (not actual.platform or actual.platform.environment != "Hosted" or
            actual.architecture != actual.process_architecture):
        raise FormatError(f"Host001: unsupported host {actual.system}/{actual.architecture} "
                          f"with {actual.process_architecture} process architecture")
    if not same(actual.platform.triple, host):
        raise FormatError(f"Host001: LLVM host target {host} is incompatible with {actual.platform.name}")
    target = identify(requested) if requested else actual.platform
    if not target:
        raise FormatError(f"Target001: unknown native target {requested}")
    if target.environment == "Freestanding":
        raise FormatError(f"Target002: {target.name} requires a Freestanding Runtime")
    if target != actual.platform:
        reason = "hosted cross-compilation is planned" if target.status == "Planned" else "hosted cross-compilation is unsupported"
        raise FormatError(f"Target002: {target.name} requires a matching host; {reason} from {actual.platform.name}")
    clang_host = subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()
    if not same(clang_host, host):
        raise FormatError(f"Host001: clang target {clang_host} is incompatible with LLVM host target {host}")
    return target


def compilation_target(host, requested=None, *, freestanding=False):
    selected = identify(requested) if requested else None
    if selected and selected.environment == "Freestanding" and freestanding:
        return selected
    return hosted_target(host, requested)


def linker_driver(target, root, requested=None):
    from Formats import FormatError

    windows = target.object_format == "COFF"
    if requested:
        local = root / requested
        available = local.resolve() if local.is_file() else shutil.which(requested)
        if not available:
            raise FormatError(f"Link001: linker does not exist: {requested}")
        path = Path(available)
    else:
        names = ("lld-link", "link") if windows else ("ld.lld", "ld", "ld.bfd", "ld.gold")
        if target.environment == "Freestanding":
            names = names[:1]
        available = next((found for name in names if (found := shutil.which(name))), None)
        if not available:
            raise FormatError(f"Link001: no supported linker for {target.name} (searched {', '.join(names)})")
        path = Path(available)
    name = path.name.lower().removesuffix(".exe")
    if windows:
        driver = {"lld-link": "lld", "link": "link"}.get(name)
        if not driver:
            raise FormatError(f"Link001: {target.name} requires lld-link or the MSVC linker")
        return ["-fuse-ld=" + driver, "-B" + str(path.resolve().parent), "-Wl,/Brepro"]
    if not re.fullmatch(r"(?:[a-z0-9_]+(?:-[a-z0-9_]+)*-)?ld(?:\.(?:lld|bfd|gold))?(?:-\d+)?", name):
        raise FormatError(f"Link001: {target.name} requires an ELF linker")
    if target.environment == "Freestanding" and not name.startswith("ld.lld"):
        raise FormatError(f"Link001: {target.name} requires ld.lld")
    return ["--ld-path=" + str(path.resolve())]


def linker_options(target, root, settings):
    from Formats import FormatError

    flags = ["--target=" + target.triple]
    if settings.get("Linker"):
        flags.extend(linker_driver(target, root, settings["Linker"]))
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
    flags.extend("-L" + str(path) for path in library_search_paths(
        (root / folder for folder in settings.get("LibraryDirectory", [])), target))
    return flags


def linker_arguments(*arguments):
    return [piece for argument in arguments for piece in ("-Xlinker", str(argument))]


def entry_linker_options(windows, entry, *, raw=False):
    if windows:
        arguments = ["/entry:" + entry, "/subsystem:console", "/nodefaultlib"]
        return ["-nostdlib", *linker_arguments(*arguments, *(("/fixed",) if raw else ()))]
    return ["-nostdlib", "-static", *linker_arguments("-e", entry),
            *(["-no-pie", *linker_arguments("--build-id=none")] if raw else [])]


def bare_metal_link(target, objects, output, entry, script=None, *, options=(), linker=None):
    from Formats import FormatError

    linker = linker or shutil.which("ld.lld")
    if not linker:
        raise FormatError(f"Link001: no ld.lld for {target.name}")
    emulation = {"X64": "elf_x86_64", "ARM64": "aarch64elf"}[target.architecture]
    return [linker, "-m", emulation, "--build-id=none", "-e", entry,
            *(("-T", script.resolve()) if script else ()), *options,
            *bare_metal_arguments(objects), "-o", output]


def bare_metal_arguments(arguments):
    """Translate the driver-form linker arguments when invoking LLD directly."""
    remaining = iter(arguments)
    result = []
    for argument in remaining:
        if argument == "-Xlinker":
            from Formats import FormatError
            value = next(remaining, None)
            if value is None:
                raise FormatError("Link001: -Xlinker requires an argument")
            result.append(value)
        elif isinstance(argument, str) and argument.startswith(("--target=", "--ld-path=")):
            continue
        elif isinstance(argument, str) and argument.startswith("-Wl,"):
            result.extend(argument[4:].split(","))
        else:
            result.append(argument)
    return result


def ordered_link_inputs(module, inputs, runtime, startup=(), whole=()):
    """Place objects before archives and put shared providers after archive references."""
    objects, archives, shared = [], [], []
    for path in inputs:
        suffix = path.suffix.lower()
        if suffix in {".o", ".obj", ".bc"}:
            objects.append(path)
        elif suffix in {".a", ".lib"}:
            archives.append(path)
        else:
            shared.append(path)
    # ELF's one-pass archive search must also see references introduced by the runtime.
    return [*startup, module, *objects, *runtime, *whole, *archives, *shared]


def link_output_options(path):
    return ["-o", str(path)]


def map_linker_options(windows, path):
    return linker_arguments("/map:" + str(path)) if windows else linker_arguments("-Map", path)


def whole_archive_options(windows, archives):
    if not archives:
        return []
    if windows:
        return linker_arguments(*(f"/wholearchive:{path}" for path in archives))
    return [*linker_arguments("--whole-archive"), *archives, *linker_arguments("--no-whole-archive")]


def freestanding_elf(data):
    from Formats import FormatError

    def read(layout, offset):
        if offset < 0 or offset + struct.calcsize(layout) > len(data):
            raise FormatError("Runtime001: truncated freestanding ELF image")
        return struct.unpack_from(layout, data, offset)

    if data[:6] != b"\x7fELF\x02\x01" or read("<H", 16)[0] != 2:
        raise FormatError("Runtime001: freestanding ELF output must be a static ELF64 executable")
    entry, table, section_table = read("<QQQ", 24)
    stride, count, section_stride, section_count, names_index = read("<HHHHH", 54)
    if stride < 56 or (section_count and (section_stride < 64 or names_index >= section_count)):
        raise FormatError("Runtime001: malformed freestanding ELF tables")
    loads = []
    for index in range(count):
        kind, flags, offset, virtual, physical, stored, size, _ = read("<IIQQQQQQ", table + stride * index)
        if kind in {2, 3}:
            raise FormatError("Runtime001: freestanding image cannot require a dynamic loader")
        if kind == 7:
            raise FormatError("Runtime001: freestanding image cannot require loader-managed TLS")
        if kind == 1:
            if flags & 3 == 3 or stored > size or offset + stored > len(data):
                raise FormatError("Runtime001: invalid or writable executable load segment")
            loads.append((flags, offset, virtual, physical, stored, size))
    if not any(flags & 1 and virtual <= entry < virtual + stored
               for flags, _, virtual, _, stored, _ in loads):
        raise FormatError("Runtime001: entry is outside initialized executable memory")
    sections = [read("<IIQQQQIIQQ", section_table + section_stride * index) for index in range(section_count)]
    if not sections:
        return entry, [(physical, data[offset:offset + stored]) for _, offset, _, physical, stored, _ in loads if stored]
    names_offset, names_size = sections[names_index][4:6]
    if names_offset + names_size > len(data):
        raise FormatError("Runtime001: truncated freestanding ELF section names")
    names = data[names_offset:names_offset + names_size]
    initialized = []
    arm64 = read("<H", 18)[0] == 183
    for name, kind, flags, virtual, offset, size, _, _, alignment, _ in sections:
        if not size or not flags & 2:
            continue
        spelling = names[name:].split(b"\0", 1)[0]
        if flags & 5 == 5:
            raise FormatError("Runtime001: an allocated section cannot be writable and executable")
        if flags & 0x400 or kind in {14, 15, 16}:
            raise FormatError("Runtime001: freestanding image cannot require hosted TLS or initialization arrays")
        if spelling.startswith(b".debug"):
            raise FormatError("Runtime001: debug information cannot occupy a freestanding load region")
        if (spelling == b".text" or spelling.startswith(b".text.")) and not flags & 4:
            raise FormatError("Runtime001: native code requires an executable section")
        if spelling == b".vectors" and (flags & 1 or (alignment and virtual % alignment) or
                                         (arm64 and (virtual % 2048 or alignment < 2048))):
            raise FormatError("Runtime001: .vectors must be aligned and read-only")
        readonly = spelling == b".vectors" or spelling == b".rodata" or spelling.startswith(b".rodata.")
        if readonly and (flags & 1 or any(mode & 2 and address <= virtual < address + loaded
                                         for mode, _, address, _, _, loaded in loads)):
            raise FormatError(f"Runtime001: {spelling.decode('ascii', errors='replace')} requires a read-only load region")
        for mode, start, address, physical, stored, loaded in loads:
            if not (address <= virtual and virtual + size <= address + loaded):
                continue
            if (flags & 1 and not mode & 2) or (flags & 4 and not mode & 1):
                continue
            if kind == 8:
                break
            if start <= offset and offset + size <= start + stored and virtual - address == offset - start:
                initialized.append((physical + offset - start, data[offset:offset + size]))
                break
        else:
            raise FormatError(f"Runtime001: {spelling.decode('ascii', errors='replace')} has no compatible load region")
    return entry, initialized


def check_freestanding(image, windows):
    from Formats import FormatError

    data = image.read_bytes()
    if not windows:
        return freestanding_elf(data)
    pe, = struct.unpack_from("<I", data, 0x3c)
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
        raise FormatError("Runtime001: freestanding PE output must be a linked executable")
    optional = pe + 24
    size, = struct.unpack_from("<H", data, pe + 20)
    directories, = struct.unpack_from("<I", data, optional + 108)
    for index in (1, 9, 13):
        if index < directories and (size < 120 + 8 * index or
                                    struct.unpack_from("<I", data, optional + 112 + 8 * index)[0]):
            service = "loader-managed TLS" if index == 9 else "Windows DLL imports"
            raise FormatError(f"Runtime001: freestanding image cannot require {service}")
    return None


def intel_hex(entry, sections, output):
    from Formats import FormatError

    def record(address, kind, payload):
        body = bytes((len(payload), address >> 8, address & 255, kind)) + payload
        return ":" + (body + bytes((-sum(body) & 255,))).hex().upper() + "\n"

    if not sections or entry > 0xffffffff:
        raise FormatError("Image001: IntelHex requires initialized sections and a 32-bit entry address")
    with output.open("w", encoding="ascii", newline="\n") as stream:
        base = -1
        end = 0
        for start, payload in sorted(sections):
            if start < end or start + len(payload) > 0x100000000:
                raise FormatError("Image001: IntelHex requires nonoverlapping 32-bit load addresses")
            end = start + len(payload)
            offset = 0
            while offset < len(payload):
                address = start + offset
                upper, low = address >> 16, address & 0xffff
                if upper != base:
                    stream.write(record(0, 4, upper.to_bytes(2, "big")))
                    base = upper
                count = min(16, 0x10000 - low, len(payload) - offset)
                stream.write(record(low, 0, payload[offset:offset + count]))
                offset += count
        stream.write(record(0, 5, entry.to_bytes(4, "big")))
        stream.write(record(0, 1, b""))


def raw_image(image, output, windows, image_format="Raw"):
    if image_format == "IntelHex" and not windows:
        intel_hex(*check_freestanding(image, windows), output)
        return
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
