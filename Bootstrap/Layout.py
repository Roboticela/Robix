"""Resolve toolchain files in a bootstrap build or a staged installation."""
import os
import json
from pathlib import Path
import re
import shutil
import tempfile
import Release


MANIFEST = "Shared/Distribution.json"
STARTUP = "Shared/Toolchain.id"
LAYOUT_VERSION = Release.METADATA["LayoutVersion"]
INSTALL_DIRECTORIES = {"Bin", "Packages", "Shared", "Library", "Documentation"}
PACKAGE_DIRECTORIES = {"Builtin", "Installed"}
RELEASE_DOCUMENTS = ("Installation.md",)
MANAGED_MODULES = (
    "Assembly.py", "Benchmark.py", "Build.py", "BuiltinCatalog.py", "Cache.py", "Distribution.py", "Encoding.py",
    "Formats.py", "Layout.py", "NewProject.py", "Packages.py", "PackageStore.py", "Performance.py", "Project.py",
    "Release.py", "Release.rxp",
    "SourceTrivia.py", "TargetSupport.py", "Targets.py", "Testing.py", "Trust.py",
)
BENCHMARK_ASSETS = ("C/Measure.c", "C/Reference.c", "Robix/Mix.rx")
LLVM_TOOLS = ("clang", "opt", "llvm-link", "lli", "llc", "llvm-ar", "llvm-as", "llvm-objcopy", "llvm-config", "llvm-readobj")
NATIVE_LLVM_TOOLS = (*LLVM_TOOLS, "llvm-dis", "llvm-nm")
EDITION = Release.METADATA["LanguageEdition"]
RELEASE = Release.METADATA["ToolchainRelease"]
RUNTIME_ABI = Release.METADATA["RuntimeAbi"]
BINARIES = ("Robix", "Robixc")
OPTIONAL_BINARIES = ("Assembler",)
HELPERS = ("Seed", "EmitObject")
RUNTIME_IR = ("Host.ll", "InterpreterMemory.ll")
BUILD_MARKER = ".RobixBuild"
BUILD_MARKER_TEXT = "Robix generated output 1\n"
OUTPUT_FOLDERS = {
    "object": ("Objects",), "static": ("Libraries", "Static"), "shared": ("Libraries", "Shared"),
    "assembly": ("Assembly",), "ir": ("LLVM",), "bitcode": ("LLVM",),
    "raw": ("Images",), "image": ("Images",),
}


def installed(root):
    return (root / MANIFEST).is_file()


def managed_installation(directory):
    directory = directory.resolve()
    if directory.name == "Toolchain" and directory.parent.name == "Shared":
        return directory.parents[1]
    return None


def require_installation(root):
    from Formats import FormatError
    from Targets import TARGETS

    if (not installed(root) or any(not (root / name).is_dir() for name in INSTALL_DIRECTORIES) or
            any(not (root / "Packages" / name).is_dir() for name in PACKAGE_DIRECTORIES)):
        raise FormatError("incomplete Robix installation")
    startup = root / STARTUP
    if not startup.is_file() or startup.is_symlink():
        raise FormatError("incomplete Robix installation: missing startup identity")
    metadata = json.loads((root / MANIFEST).read_text(encoding="utf-8"))
    target = TARGETS.get(host_folder())
    if (not isinstance(metadata, dict) or not target or metadata.get("Target") != target.name or
            metadata.get("LayoutVersion") != LAYOUT_VERSION or metadata.get("LanguageEdition") != EDITION or
            metadata.get("RuntimeAbi") != RUNTIME_ABI or not isinstance(metadata.get("LLVMVersion"), str) or
            startup.read_text(encoding="utf-8") != startup_info(target, metadata["LLVMVersion"])):
        raise FormatError("incompatible Robix installation identity")
    return target


def startup_info(target, llvm, channel=None, *, release=None):
    version = Release.metadata(channel)
    fields = {"LayoutVersion": LAYOUT_VERSION, "Target": target.name, "PlatformAbi": target.abi,
              "LanguageEdition": EDITION, "RuntimeAbi": RUNTIME_ABI, "ToolchainRelease": release or RELEASE,
              "LLVMVersion": llvm, "ReleaseChannel": version["ReleaseChannel"],
              "ManifestSchema": version["ManifestSchema"], "BootstrapAbi": version["BootstrapAbi"]}
    return "".join(f"{name}={value}\n" for name, value in fields.items())


def host_folder():
    from Targets import host_identity

    host = host_identity()
    return host.system + host.process_architecture


def binary_name(name):
    return name + (".exe" if os.name == "nt" else "")


def release_binary(name, target):
    return name + (".exe" if target.system == "Windows" else "")


def library_name(target):
    return "RobixRuntime-" + target + (".lib" if target.startswith("Windows") else ".a")


def library_inventory(target):
    directory = Path("Library") / target.name
    return {
        "CompilerSeed": directory / release_binary("Seed", target),
        "SharedNativeEmitter": directory / release_binary("EmitObject", target),
        "TargetRuntime": directory / library_name(target.name),
    }


def library_root(path):
    for parent in (path, *path.parents):
        if parent.name.casefold() == "library" and installed(parent.parent):
            return parent
    return None


def allow_package_store(path):
    from Formats import FormatError
    if library_root(path.absolute()) or library_root(path.resolve()):
        raise FormatError("store packages outside the Robix installation's Library directory")


def tool(root, name):
    if installed(root):
        root = root / "Bin" if name in BINARIES else root / "Library" / host_folder()
    return root / binary_name(name)


def support(root, name):
    if not installed(root):
        return root / name
    target = host_folder()
    if name == "Host.o":
        return root / "Library" / target / library_name(target)
    return root / "Shared" / target / name


def builtin(root):
    return root / ("Packages/Builtin" if installed(root) else "Packages")


def allow_output(root, path):
    resolved = path.resolve()
    if (installed(root) and resolved.is_relative_to(root.resolve()) or
            library_root(path.absolute()) or library_root(resolved)):
        from Formats import FormatError
        raise FormatError("write project output outside the Robix installation")


def build_area(root, name, target, profile="Development"):
    from Formats import FormatError
    from Targets import identify

    root = root.resolve()
    if name in {"", ".", ".."} or Path(name).name != name:
        raise FormatError("expected a single build name")
    if name.casefold() in {"cache", "reports", "tests"} or (
            name.casefold() == "bootstrap" and (root / "Bootstrap/Build.py").is_file()):
        raise FormatError(f"Build/{name} is reserved")
    match = identify(target)
    label = match.name if match else target
    if (not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", label) or
            not re.fullmatch(r"[A-Z][A-Za-z0-9]*", profile)):
        raise FormatError("expected a target and profile directory name")
    area = root / "Build" / name / label
    if profile != "Development":
        area = area / "Profiles" / profile
    for parent in (area, *area.parents):
        if parent == root:
            break
        if parent.is_symlink() or parent.resolve() != parent:
            raise FormatError(f"generated build directory cannot be a link: {parent}")
    return area


def artifact_output(area, kind, filename):
    from Formats import FormatError

    path = area.joinpath(*OUTPUT_FOLDERS.get(kind, ()), filename)
    if path.resolve() != path or path.is_symlink() or not path.is_relative_to(area):
        raise FormatError(f"generated output cannot use a linked or external path: {path}")
    return path


def prepare_area(area):
    from Formats import FormatError

    area.mkdir(parents=True, exist_ok=True)
    marker = area / BUILD_MARKER
    if not marker.exists() and not marker.is_symlink():
        with tempfile.NamedTemporaryFile(dir=area, prefix=".RobixBuild-", delete=False) as stream:
            staged = Path(stream.name)
            stream.write(BUILD_MARKER_TEXT.encode("ascii"))
        try:
            # Publish a complete marker without replacing an existing claim.
            if os.name == "nt":
                staged.rename(marker)
            else:
                os.link(staged, marker)
        except FileExistsError:
            pass
        finally:
            staged.unlink(missing_ok=True)
    if marker.is_symlink() or not marker.is_file() or marker.read_text(encoding="ascii") != BUILD_MARKER_TEXT:
        raise FormatError(f"invalid generated build marker at {marker}")


def clean_area(area):
    from Formats import FormatError

    if not area.exists():
        return False
    marker = area / BUILD_MARKER
    if not marker.exists() and {path.name for path in area.iterdir()} == {"Profiles"}:
        return False
    if (area.is_symlink() or area.resolve() != area or marker.is_symlink() or not marker.is_file() or
            marker.read_text(encoding="ascii") != BUILD_MARKER_TEXT):
        raise FormatError(f"clean requires an owned generated build directory: {area}")
    generated = {"", ".a", ".asm", ".bc", ".bin", ".dll", ".elf", ".exe", ".img", ".lib", ".ll",
                 ".map", ".o", ".obj", ".out", ".pdb", ".s", ".so"}
    retained = area / "Profiles"
    disposable = [path for path in area.iterdir() if path != retained]
    for path in (entry for child in disposable for entry in (child, *child.rglob("*"))):
        if path.is_symlink() or path.resolve() != path or not path.is_relative_to(area) or (
                not path.is_dir() and (not path.is_file() or
                (path.suffix.lower() not in generated and not re.search(r"\.so(?:\.\d+)+$", path.name)) or
                (path.suffix == "" and path != marker and (os.name == "nt" or not os.access(path, os.X_OK))))):
            raise FormatError(f"clean found a linked or non-generated file: {path}")
    for child in disposable:
        if child.is_dir():
            shutil.rmtree(child)
        else:
            child.unlink()
    if not retained.exists() and not retained.is_symlink():
        area.rmdir()
    return True
