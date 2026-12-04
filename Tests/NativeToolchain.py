"""Check toolchain policy and run a staged release without build-only tools."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Assembly
import Distribution
from Formats import FormatError
import Layout
import NativeToolchain
import Targets


def reject_version():
    for text in ("LLVM version 18.1.7", "clang version 19.1.1", ""):
        try:
            NativeToolchain.require_version("opt", text, "18.1.8")
        except FormatError as error:
            assert "requires LLVM 18.1.8" in str(error)
        else:
            raise AssertionError("a mismatched LLVM tool was accepted")


def verify_linux_selection(work):
    linux = Targets.TARGETS["LinuxX64"]
    headers = work / "Include"
    (headers / "llvm-c").mkdir(parents=True)
    (headers / "llvm-c/TargetMachine.h").touch()
    version = NativeToolchain.POLICY["LLVMRelease"]
    llvm_queries = {
        ("--host-target",): linux.triple, ("--version",): version,
        ("--includedir",): str(headers), ("--libdir",): str(work),
        ("--link-shared", "--libs"): "-lLLVM-18",
    }

    def output(tool, *args):
        if tool == "llvm-config":
            return llvm_queries[args]
        if tool == "ld":
            return "GNU ld (GNU Binutils) 2.42"
        assert args == ("--version",)
        return f"LLVM version {version}"

    with (patch.object(NativeToolchain, "command", side_effect=output) as calls,
          patch.object(Targets, "hosted_target", return_value=linux),
          patch.object(Layout, "host_folder", return_value=linux.name)):
        profile = NativeToolchain.check(bootstrap=True)
    assert profile["Target"] == linux.name and profile["Linker"].startswith("GNU ld")
    assert profile["CxxStandard"] == 17
    calls.assert_any_call("llvm-config", "--link-shared", "--libs")


def verify_release(release, work):
    manifest = Distribution.verify(release)
    assert manifest["NativeToolchain"]["Target"] == Layout.host_folder()
    assert set(Layout.NATIVE_LLVM_TOOLS) == set(manifest["ExternalTools"])
    path = work / "NativeTools"
    path.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    tools = set(Layout.NATIVE_LLVM_TOOLS)
    tools.add("lld-link" if os.name == "nt" else "ld")
    for tool in sorted(tools):
        source = Path(shutil.which(tool)).resolve()
        destination = path / (tool + suffix)
        if os.name != "nt":
            destination.symlink_to(source)
        else:
            try:
                os.link(source, destination)
            except OSError:
                shutil.copy2(source, destination)
    if os.name == "nt":
        llvm_bin = Path(NativeToolchain.command("llvm-config", "--bindir"))
        for dll in llvm_bin.glob("*.dll"):
            try:
                os.link(dll, path / dll.name)
            except OSError:
                shutil.copy2(dll, path / dll.name)
    source = work / "Program.rx"
    source.write_text("Function Main(): Int32 { Return 0; }\n", encoding="ascii")
    library_source = work / "Library.rx"
    library_source.write_text("Function Answer(): Int32 { Return 42; }\n", encoding="ascii")
    native = work / Layout.binary_name("Program")
    shared = work / ("Library.dll" if os.name == "nt" else "Library.so")
    with patch.dict(os.environ, {"PATH": str(path)}):
        assert all(shutil.which(tool) is None for tool in ("clang++", "cl", "g++", "cmake", "python"))
        for tool, args in (("Robixc", (source, native, "--DebugInfo")), ("Robix", (source,)),
                           ("Robixc", (library_source, shared, "--Emit", "Shared"))):
            result = subprocess.run([Layout.tool(release, tool), *args], cwd=work, capture_output=True, timeout=45)
            assert result.returncode == 0, result
        subprocess.run([native], check=True, timeout=45)
        assert shared.stat().st_size

    if "--Debugger" in sys.argv:
        Assembly.debug(native)


if __name__ == "__main__":
    reject_version()
    NativeToolchain.check(bootstrap=True, probe=True)
    with TemporaryDirectory(prefix="RobixNativeToolchain-") as folder:
        work = Path(folder)
        verify_linux_selection(work)
        verify_release(Path(sys.argv[1]).resolve(), work)
    print("Matched LLVM, native probes, dependency audit and C++-free release workflows passed")
