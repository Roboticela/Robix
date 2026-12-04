"""Installed target support inventory and native-runtime validation."""
import json
import re
import struct

from Formats import FormatError
import Layout
import Targets


CATALOG = "Shared/Targets.json"
LLVM = "Shared/LLVM/Dependencies.json"
LLVM_LICENSE = "Shared/LLVM/License.txt"
IDENTITY = "Target.id"
ROLES = {
    "StartupObjects": {"Directory": "Startup", "Source": "External"},
    "LinkerSupport": {"Directory": "Linker", "Source": "External"},
    "SystemLibraries": {"Directory": "SystemLibraries", "Source": "External"},
    "Bindings": {"Directory": "Bindings", "Source": "Reserved"},
}


def identity(target):
    return f"Target={target.name}\nPlatformAbi={target.abi}\n"


def llvm_dependencies(host, llvm, *, native_profile=False):
    return {"Provider": "LLVM Project", "Version": llvm, "Delivery": "External",
            "Tools": list(Layout.NATIVE_LLVM_TOOLS if native_profile else Layout.LLVM_TOOLS),
            "NativeLibrary": "LLVM-C.dll" if host.system == "Windows" else "LLVM shared library",
            "License": "Apache-2.0 WITH LLVM-exception", "Attribution": "https://llvm.org/LICENSE.txt"}


def catalog(host, minimal=False, cross=(), *, registry_version=Targets.REGISTRY_VERSION):
    rows = {}
    names = Targets.LEGACY_TARGET_NAMES if registry_version == 1 else Targets.TARGETS
    for name in names:
        target = Targets.TARGETS[name]
        actual = target == host
        hosted = target.environment == "Hosted"
        prefix = f"Shared/{target.name}"
        rows[target.name] = {
            "TargetTriple": target.triple, "PlatformAbi": target.abi,
            "Role": "HostRequired" if actual else "CrossOnly",
            "Availability": "Installed" if actual else "Configured" if target.name in cross else "Omitted" if minimal else "Reserved",
            "PlatformProvider": ("Windows SDK and MSVC runtime" if target.system == "Windows" else
                                 "Linux sysroot and GNU runtime" if hosted else "Project startup and memory layout"),
            "SDK": {"Source": "External", "Arch": target.architecture, "Abi": target.abi} if hosted else None,
            "Support": {role: {**fields, "Directory": prefix + "/" + fields["Directory"]}
                        for role, fields in ROLES.items() if hosted or role != "SystemLibraries"},
            "RuntimeIr": [f"{prefix}/{name}" for name in Layout.RUNTIME_IR] if actual else [],
            "RuntimeLibrary": f"Library/{target.name}/{Layout.library_name(target.name)}" if actual else None,
        }
        if registry_version != 1:
            rows[target.name]["Descriptor"] = Targets.describe(target, host)
    return {"Schema": registry_version, "Host": host.name, "Minimal": minimal, "Targets": rows}


def cross_reference(host, target, llvm):
    return (f'Toolchain {target.name} {{\n    HostTarget = "{host.name}";\n'
            f'    TargetTriple = "{target.triple}";\n    LLVMVersion = "{llvm}";\n}}\n')


def object_machine(data, target):
    if target.object_format == "COFF":
        return len(data) >= 20 and data[:2] == struct.pack("<H", target.machine_id)
    if target.object_format != "ELF":
        return False
    elf_class, header_size = (2, 64) if target.pointer_width == 64 else (1, 52)
    encoding, byte_order = (1, "<") if target.endianness == "Little" else (2, ">")
    return (len(data) >= header_size and data.startswith(b"\x7fELF" + bytes((elf_class, encoding))) and
            data[16:20] == struct.pack(byte_order + "HH", 1, target.machine_id))


def check_archive(data, target):
    if not data.startswith(b"!<arch>\n"):
        return False
    offset = 8
    count = 0
    while offset < len(data):
        header = data[offset:offset + 60]
        length = header[48:58].strip()
        if len(header) != 60 or header[58:] != b"`\n" or not length.isdigit():
            return False
        size = int(length)
        start = offset + 60
        end = start + size
        if end > len(data):
            return False
        name = header[:16].rstrip()
        if name not in {b"/", b"//", b"/SYM64/"}:
            if not object_machine(data[start:end], target):
                return False
            count += 1
        offset = end + size % 2
    return bool(count) and offset == len(data)


def require_host(root, target):
    profile = root / "Shared" / target.name / IDENTITY
    if not profile.is_file() or profile.resolve() != profile or profile.read_text(encoding="ascii") != identity(target):
        raise FormatError(f"missing or incompatible {target.name} target support")
    for name in Layout.RUNTIME_IR:
        path = Layout.support(root, name)
        match = (re.search(r'(?m)^target triple = "([^"]+)"$', path.read_text(encoding="utf-8"))
                 if path.is_file() and path.resolve() == path else None)
        if not match or not Targets.same(match[1], target.triple):
            raise FormatError(f"{name}: incompatible {target.name} runtime IR")
    archive = Layout.support(root, "Host.o")
    if not archive.is_file() or archive.resolve() != archive or not check_archive(archive.read_bytes(), target):
        raise FormatError(f"incompatible {target.name} native runtime archive")


def validate_library(root, target):
    inventory = Layout.library_inventory(target)
    area = root / "Library"
    directory = area / target.name
    if (not area.is_dir() or area.resolve() != area or set(area.iterdir()) != {directory} or
            not directory.is_dir() or directory.resolve() != directory or
            set(directory.iterdir()) != {root / path for path in inventory.values()} or
            any(not (root / path).is_file() or (root / path).resolve() != root / path for path in inventory.values())):
        raise FormatError("native library area contains missing or unapproved components")


def verify(root, manifest, host, files):
    minimal = manifest.get("MinimalTargetSupport")
    if type(minimal) is not bool:
        raise FormatError("release must declare its target-support profile")
    cross = manifest.get("CrossTargets")
    registry_version = manifest.get("TargetRegistryVersion", 1)
    names = Targets.LEGACY_TARGET_NAMES if registry_version == 1 else Targets.TARGETS
    if (not isinstance(cross, list) or any(not isinstance(name, str) or name not in names or name == host.name
                                          for name in cross) or cross != sorted(set(cross))):
        raise FormatError("invalid cross-target release inventory")
    expected = catalog(host, minimal, cross, registry_version=registry_version)
    if json.loads((root / CATALOG).read_text(encoding="utf-8")) != expected:
        raise FormatError("incompatible target-support inventory")
    dependencies = llvm_dependencies(host, manifest["LLVMVersion"], native_profile="NativeToolchain" in manifest)
    if json.loads((root / LLVM).read_text(encoding="utf-8")) != dependencies:
        raise FormatError("incorrect LLVM dependency inventory or attribution")
    license_text = (root / LLVM_LICENSE).read_text(encoding="utf-8")
    if "Apache License" not in license_text or "LLVM Exceptions" not in license_text:
        raise FormatError("LLVM license or exceptions are missing")
    identities = {f"Shared/{name}/{IDENTITY}" for name, row in expected["Targets"].items()
                  if row["Availability"] != "Omitted"}
    shared = {"Shared/Toolchain", "Shared/LLVM", Layout.MANIFEST, Layout.STARTUP, CATALOG}
    shared |= {f"Shared/{name}" for name, row in expected["Targets"].items() if row["Availability"] != "Omitted"}
    if {path.relative_to(root).as_posix() for path in (root / "Shared").iterdir()} != shared:
        raise FormatError("unexpected shared target or SDK directory")
    references = {f"Shared/{name}/Toolchain.rxp" for name in cross}
    allowed = identities | references | {CATALOG, LLVM, LLVM_LICENSE, Layout.STARTUP,
                                          *(f"Shared/{host.name}/{name}" for name in Layout.RUNTIME_IR)}
    allowed |= {f"Shared/Toolchain/{name}" for name in Layout.MANAGED_MODULES}
    allowed |= {f"Shared/Toolchain/Benchmarks/{name}" for name in Layout.BENCHMARK_ASSETS}
    if {name for name in files if name.startswith("Shared/")} != allowed:
        raise FormatError("shared support contains unapproved native files or SDK content")
    validate_library(root, host)
    for name in identities:
        target = Targets.TARGETS[name.split("/")[1]]
        if (root / name).read_text(encoding="ascii") != identity(target):
            raise FormatError(f"incompatible target identity for {target.name}")
    for name in cross:
        path = root / "Shared" / name / "Toolchain.rxp"
        if path.read_text(encoding="utf-8") != cross_reference(host, Targets.TARGETS[name], manifest["LLVMVersion"]):
            raise FormatError(f"incompatible cross-target toolchain reference for {name}")
    require_host(root, host)
