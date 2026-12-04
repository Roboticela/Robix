"""Hosted target selection and platform-specific native tooling."""
from dataclasses import asdict, dataclass
from pathlib import Path
import re
import shutil
import struct
import subprocess


@dataclass(frozen=True)
class Target:
    name: str
    triple: str
    system: str
    architecture: str
    abi: str
    status: str


TARGETS = {target.name: target for target in (
    Target("WindowsX64", "x86_64-pc-windows-msvc", "Windows", "X64", "MSVC", "Initial"),
    Target("LinuxX64", "x86_64-unknown-linux-gnu", "Linux", "X64", "GNU", "Initial"),
    Target("WindowsARM64", "aarch64-pc-windows-msvc", "Windows", "ARM64", "MSVC", "Planned"),
    Target("LinuxARM64", "aarch64-unknown-linux-gnu", "Linux", "ARM64", "GNU", "Planned"),
)}


def identify(value):
    if value in TARGETS:
        return TARGETS[value]
    parts = value.lower().split("-")
    architecture = {"x86_64": "X64", "aarch64": "ARM64", "arm64": "ARM64"}.get(parts[0])
    for target in TARGETS.values():
        abi = target.abi.lower()
        if target.architecture == architecture and target.system.lower() in parts and any(
                part == abi or (abi == "msvc" and part.startswith(abi) and part[len(abi):].replace(".", "").isdigit())
                for part in parts):
            return target
    return None


def catalog(host):
    return {"HostTriple": host, "Host": asdict(identify(host)) if identify(host) else None,
            "Targets": [asdict(target) for target in TARGETS.values()]}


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
    windows = target.system == "Windows"
    return {
        "executable": ".exe" if windows else ".elf" if freestanding else "",
        "object": ".obj" if windows else ".o", "static": ".lib" if windows else ".a",
        "shared": ".dll" if windows else ".so", "ir": ".ll", "bitcode": ".bc",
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
    if role == "Import" and target.system != "Windows":
        raise FormatError("Import libraries use the Windows COFF format")
    suffix = (f".{role}.lib" if target.system == "Windows" and role in {"Static", "Import"}
              else artifact_suffix(role.lower(), target))
    return ".".join([package, *([module] if module else []), target.name]) + suffix


def hosted_target(host, requested=None):
    from Formats import FormatError

    target = identify(requested or host)
    if target and target.status == "Planned":
        raise FormatError(f"{target.name} hosted cross-compilation is planned")
    if not target or not same(requested or host, host):
        raise FormatError(f"native Robix builds require WindowsX64 or LinuxX64 on the matching host ({host})")
    clang_host = subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()
    if not same(clang_host, host):
        raise FormatError(f"clang target {clang_host} is incompatible with LLVM host target {host}")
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
