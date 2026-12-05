"""Validate the native LLVM and C++ bootstrap toolchain."""
import json
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

from Formats import FormatError
import Layout
import Targets
from Assembly import debugger_path


POLICY = json.loads(Path(__file__).with_suffix(".json").read_text(encoding="utf-8"))
VERSION = re.compile(r"\b(?:clang version|LLVM version|LLD)\s+(\d+\.\d+\.\d+)(?=\s|$)")


def command(tool, *args):
    executable = shutil.which(tool)
    if not executable:
        raise FormatError(f"native toolchain requires {tool} on PATH")
    result = subprocess.run([executable, *args], capture_output=True, text=True, errors="replace", timeout=30)
    if result.returncode:
        raise FormatError(f"{tool} failed: {(result.stderr or result.stdout).strip()}")
    return result.stdout.strip()


def require_version(tool, output, expected):
    match = VERSION.search(output)
    installed = match[1] if match else output
    if installed != expected:
        raise FormatError(f"{tool} requires LLVM {expected}; found {installed.splitlines()[0] if installed else 'no version'}")
    return installed


def check(*, bootstrap=False, probe=False):
    triple = command("llvm-config", "--host-target")
    target = Targets.hosted_target(triple)
    host = POLICY["Hosts"][target.system]
    if target.name != Layout.host_folder() or target.name not in host["Targets"]:
        raise FormatError(f"native toolchain target {target.name} does not match this host")
    llvm = POLICY["LLVMRelease"]
    require_version("llvm-config", command("llvm-config", "--version"), llvm)
    required = set(Layout.NATIVE_LLVM_TOOLS) - {"llvm-config"}
    if bootstrap:
        required.add("clang++")
    if probe:
        required.update(POLICY["Inspection"].values())
    versions = {"llvm-config": llvm}
    for tool in sorted(required):
        versions[tool] = require_version(tool, command(tool, "--version"), llvm)
    linker = host["Linker"]
    linker_version = command(linker, "--version").splitlines()[0]
    if linker == "lld-link":
        require_version(linker, linker_version, llvm)
    if bootstrap:
        headers = Path(command("llvm-config", "--includedir"))
        if not (headers / "llvm-c/TargetMachine.h").is_file():
            raise FormatError("LLVM bootstrap requires the LLVM C API headers")
        libraries = Path(command("llvm-config", "--libdir"))
        if target.system == "Windows":
            if not (libraries / "LLVM-C.lib").is_file():
                raise FormatError("the Windows bootstrap requires LLVM-C.lib")
        else:
            command("llvm-config", "--link-shared", "--libs")
    report = {"Backend": POLICY["Backend"], "Target": target.name, "LLVMVersion": llvm,
              "Tools": versions, "Linker": linker_version}
    if bootstrap:
        report["CxxStandard"] = POLICY["CxxStandard"]
    if probe:
        probe_native(target, bootstrap)
    try:
        debugger = debugger_path()
    except FormatError:
        pass
    else:
        report["Debugger"] = Path(debugger).name
    return report


def probe_native(target, bootstrap):
    with TemporaryDirectory(prefix="RobixNativeProbe-") as temporary:
        directory = Path(temporary)
        source = directory / ("Probe.cpp" if bootstrap else "Probe.c")
        body = ("#include <filesystem>\nint main() { return std::filesystem::path(\".\").empty(); }\n"
                if bootstrap else "#include <stdio.h>\nint main(void) { return puts(\"Robix\") < 0; }\n")
        source.write_text(body, encoding="ascii")
        obj = directory / "Probe.o"
        archive = directory / Layout.library_name(target.name)
        executable = directory / Layout.binary_name("Probe")
        compiler = "clang++" if bootstrap else "clang"
        standard = [f"-std=c++{POLICY['CxxStandard']}"] if bootstrap else []
        command(compiler, *standard, "-c", source, "-o", obj)
        tools = POLICY["Inspection"]
        command(tools["Object"], "--file-headers", obj)
        command(tools["Archiver"], "rcs", archive, obj)
        flags = ["-fuse-ld=lld"] if target.system == "Windows" else []
        command(compiler, *flags, obj, "-o", executable)
        command(tools["Executable"], "--file-headers", executable)
        command(tools["Disassembly"], "-d", obj)
        command(str(executable))
