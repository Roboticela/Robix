"""Test the hosted loader boundary and the managed emulator contract."""
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Assembly
import Components
from Formats import FormatError
import Layout
import Packages
import Targets


def verify(build, work):
    work.mkdir()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    host = Targets.host_identity().platform
    foreign = "LinuxARM64" if host.architecture == "X64" else "LinuxX64"
    source = work / "Standalone.s"
    body = {"X64": "movl $42, %eax", "ARM64": "mov w0, #42"}[host.architecture]
    source.write_text(f".text\n.globl main\nmain:\n {body}\n ret\n", encoding="ascii")

    def command(*args, status=0):
        result = subprocess.run([*cli, *args], capture_output=True, text=True, timeout=55, cwd=work)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    run = ("run-assembly", source)
    assert "TrustedAssembly" in command(*run, status=1).stderr
    command(*run, "--TrustedAssembly", status=42)
    command("interpret", source, "--TrustedAssembly", "--Target", host.name, status=42)
    managed = subprocess.run([Layout.tool(build, "Robix"), "Assembly", source, "--TrustedAssembly"],
                             cwd=ROOT, capture_output=True, text=True, timeout=55)
    assert managed.returncode == 42, managed.stderr
    assert "matching native host" in command(*run, "--TrustedAssembly", "--Target", foreign, status=1).stderr
    assert "matching native host" in command(*run, "--TrustedAssembly", "--Target", "BareMetalX64", status=1).stderr
    assert "Timeout must be positive" in command(*run, "--TrustedAssembly", "--Timeout", "0", status=1).stderr
    assert "requires --Emulator" in command(*run, "--TrustedAssembly", "--EmulatorArg", "input", status=1).stderr
    assert "available executable" in command(*run, "--TrustedAssembly", "--Emulator",
                                               work / "MissingEmulator", status=1).stderr

    shim = work / "Emulator.py"
    observed = work / "Guest.json"
    shim.write_text("""import json
from pathlib import Path
import sys
guest = Path(sys.argv[3])
assert guest.is_file()
Path(sys.argv[1]).write_text(json.dumps([sys.argv[2], str(guest)]))
sys.exit(17)
""", encoding="ascii")
    command(*run, "--TrustedAssembly", "--Emulator", sys.executable,
            "--EmulatorArg", shim, "--EmulatorArg", observed, "--EmulatorArg", "two words", status=17)
    argument, guest = json.loads(observed.read_text())
    assert argument == "two words" and not Path(guest).parent.exists()
    assert Path(guest).suffix == (".exe" if host.system == "Windows" else ".elf")

    assembled = work / ("Permissions.exe" if host.system == "Windows" else "Permissions.elf")
    command("compile", source, assembled, "--TrustedAssembly")
    verify_permissions(assembled, host, Targets.TARGETS[foreign])
    if host.system == "Windows" and shutil.which("ld.lld"):
        foreign_target = Targets.TARGETS["LinuxARM64"]
        guest_source = work / "Guest.s"
        guest_source.write_text(".text\n.globl Entry\nEntry:\n mov w0, #42\n ret\n", encoding="ascii")
        guest_image = work / "Permissions.elf"
        command("compile", guest_source, guest_image, "--TrustedAssembly",
                "--Target", foreign_target.name, "--EntryPoint", "Entry")
        verify_permissions(guest_image, foreign_target, host)
        command("run-assembly", guest_source, "--TrustedAssembly", "--Target", foreign_target.name,
                "--EntryPoint", "Entry", "--Emulator", sys.executable, "--EmulatorArg", shim,
                "--EmulatorArg", observed, "--EmulatorArg", "foreign image", status=17)
        argument, guest = json.loads(observed.read_text())
        assert argument == "foreign image" and Path(guest).suffix == ".elf" and not Path(guest).parent.exists()

    source.write_text(".text\n.globl main\nmain:\n invalid_instruction\n", encoding="ascii")
    assert "Assembly006" in command(*run, "--TrustedAssembly", status=1).stderr
    branch = "jmp Loop" if host.architecture == "X64" else "b Loop"
    source.write_text(f".text\n.globl main\nmain:\nLoop:\n {branch}\n", encoding="ascii")
    assert "exceeded Timeout" in command(*run, "--TrustedAssembly", "--Timeout", "1", status=1).stderr
    undefined = "ud2" if host.architecture == "X64" else "udf #0"
    source.write_text(f".text\n.globl main\nmain:\n {undefined}\n", encoding="ascii")
    fault = command(*run, "--TrustedAssembly", "--Timeout", "8", status=1 if host.system == "Windows" else 132)
    assert "Assembly011" in fault.stderr and ("illegal instruction" in fault.stderr or "SIGILL" in fault.stderr)

    with patch.object(Assembly, "debugger_path", return_value="gdb"), patch.object(
            Assembly.subprocess, "check_output", return_value="GNU gdb 15.1\n"), patch.object(
            Assembly.subprocess, "run") as debugger:
        Assembly.debug(assembled, breakpoint="main")
        args = debugger.call_args.args[0]
        assert {"break main", "run", "info registers", "x/8i $pc"} <= set(args)

    catalog = Packages.catalog(ROOT / "Packages/Builtin")
    owners = Components.check_package_ownership(ROOT, catalog)
    for name in ("Native", "Emulation"):
        assert owners[f"Robix.Assembly.Execution.{name}"]["Source"] == "Bootstrap/Assembly.py"


def verify_permissions(assembled, host, foreign):
    Assembly.verify_execution_image(assembled, host)
    original = assembled.read_bytes()

    def rejects(data, descriptor=host):
        assembled.write_bytes(data)
        try:
            Assembly.verify_execution_image(assembled, descriptor)
        except FormatError as error:
            assert "Assembly009" in str(error), error
        else:
            raise AssertionError("unsafe or incompatible executable image was accepted")

    rejects(original[:24])
    rejects(original, foreign)
    data = bytearray(original)
    if host.system == "Windows":
        pe, = struct.unpack_from("<I", data, 0x3C)
        sections, = struct.unpack_from("<H", data, pe + 6)
        optional, = struct.unpack_from("<H", data, pe + 20)
        for index in range(sections):
            flags = pe + 24 + optional + 40 * index + 36
            mode, = struct.unpack_from("<I", data, flags)
            if mode & 0x20000000:
                struct.pack_into("<I", data, flags, mode | 0x80000000)
                break
        rejects(data)
        data = bytearray(original)
        protections, = struct.unpack_from("<H", data, pe + 24 + 70)
        struct.pack_into("<H", data, pe + 24 + 70, protections & ~0x100)
        rejects(data)
    else:
        table, = struct.unpack_from("<Q", data, 32)
        stride, count = struct.unpack_from("<HH", data, 54)
        for selected, mask in ((1, 3), (0x6474E551, 1)):
            data = bytearray(original)
            for index in range(count):
                offset = table + stride * index
                kind, flags = struct.unpack_from("<II", data, offset)
                if kind == selected:
                    struct.pack_into("<I", data, offset + 4, flags | mask)
                    break
            rejects(data)

if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("Assembly execution, image permissions, process faults, and emulator boundaries passed.")
