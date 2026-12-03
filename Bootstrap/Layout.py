"""Resolve toolchain files in a bootstrap build or a staged installation."""
import os


MANIFEST = "Shared/Distribution.json"
EDITION = "1"
RUNTIME_ABI = "1"
BINARIES = ("Robix", "Robixc")
HELPERS = ("Seed", "EmitObject")
RUNTIME_IR = ("Host.ll", "InterpreterMemory.ll")


def installed(root):
    return (root / MANIFEST).is_file()


def host_folder():
    return "WindowsX64" if os.name == "nt" else "LinuxX64"


def binary_name(name):
    return name + (".exe" if os.name == "nt" else "")


def library_name(target):
    return "RobixRuntime-" + target + (".lib" if os.name == "nt" else ".a")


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
    if installed(root) and path.resolve().is_relative_to(root.resolve()):
        from Formats import FormatError
        raise FormatError("write project output outside the Robix installation")
