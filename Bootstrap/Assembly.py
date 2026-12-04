"""Native assembler, debugger and emulator integration for Robix."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from Formats import FormatError
import Targets

SOURCES = {".s", ".asm"}
NATIVE_SUFFIX = ".exe" if os.name == "nt" else ""


def host_target():
    return subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()


def assemble(source, output, *, emit="object", target=None, dialect="Gnu",
             trusted=False, entry_point=None, linker_script=None):
    if not trusted:
        raise FormatError("assembly requires --TrustedAssembly")
    if source.suffix.lower() not in SOURCES:
        raise FormatError("assembly source requires .s or .asm")
    if not source.is_file():
        raise FormatError(f"assembly source does not exist: {source}")
    if target and not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", target):
        raise FormatError("Target must be a target triple")
    if entry_point and not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.$]*", entry_point):
        raise FormatError("EntryPoint must be an assembler symbol")
    if emit == "object" and (entry_point or output.suffix.lower() not in {".o", ".obj"}):
        raise FormatError("assembly object output requires .o or .obj")
    if emit == "executable" and output.suffix.lower() not in {"", ".exe", ".elf", ".out"}:
        raise FormatError("assembly executable requires a native executable destination")
    named = Targets.identify(target) if target else None
    selected = named.triple if named else target or host_target()
    pe_coff = named.object_format == "COFF" if named else ("windows" in selected or "mingw" in selected)
    if linker_script and (emit != "executable" or pe_coff or "darwin" in selected or
                          not linker_script.is_file()):
        raise FormatError("assembly LinkerScript requires an existing script and ELF executable output")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        temp = Path(tmp)
        obj = temp / "module.o"
        artifact = obj
        if dialect == "Masm":
            if not pe_coff or not selected.startswith(("x86_64", "i386", "i686")):
                raise FormatError("Masm requires an x86 Windows target")
            width = "--m64" if selected.startswith("x86_64") else "--m32"
            subprocess.run(["llvm-ml", width, "/c", "/Fo", obj, source.resolve()], check=True)
        else:
            subprocess.run(["clang", "-target", selected, "-x", "assembler",
                            "-c", source.resolve(), "-o", obj], check=True)
        if emit == "executable":
            artifact = temp / ("program" + (".exe" if pe_coff else ""))
            flags = ["-fuse-ld=lld"]
            if entry_point:
                flags += ["-nostdlib"]
                if pe_coff:
                    flags += [f"-Wl,/entry:{entry_point}", "-Wl,/subsystem:console", "-Wl,/nodefaultlib"]
                else:
                    flags += ["-static", "-Xlinker", "-e", "-Xlinker", entry_point]
            elif not Targets.same(selected, host_target()):
                raise FormatError("foreign assembly executable requires --EntryPoint")
            if linker_script:
                flags += ["-Xlinker", "-T", "-Xlinker", linker_script.resolve()]
            subprocess.run(["clang", "-target", selected, obj, *flags, "-o", artifact], check=True)
        os.replace(artifact, output)


def run_assembly(source, *, trusted, target=None, dialect="Gnu", entry_point=None, emulator=None, emulator_args=(), linker_script=None):
    if emulator_args and not emulator:
        raise FormatError("EmulatorArg requires --Emulator")
    if target and not Targets.same(target, host_target()) and not emulator:
        raise FormatError("foreign assembly execution requires --Emulator")
    with tempfile.TemporaryDirectory() as tmp:
        program = Path(tmp) / ("assembly" + NATIVE_SUFFIX)
        assemble(source, program, emit="executable", trusted=trusted, target=target,
                 dialect=dialect, entry_point=entry_point, linker_script=linker_script)
        # The emulator is a separate process. LLVM is used only to build the image.
        command = [emulator, *emulator_args, program] if emulator else [program]
        return subprocess.run(command).returncode


def disassemble(path):
    subprocess.run(["llvm-objdump", "-d", path.resolve()], check=True)


def debugger_path(debugger=None):
    if debugger is None and os.name == "nt":
        debugger = shutil.which("cdb")
        if not debugger:
            kits = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)"))
            candidate = kits / "Windows Kits/10/Debuggers/x64/cdb.exe"
            if candidate.is_file():
                debugger = str(candidate)
    path = shutil.which(debugger or "gdb")
    if not path:
        raise FormatError("debugging requires CDB from the Windows SDK or GDB 8.1 or later" if os.name == "nt"
                          else "debugging requires GDB 8.1 or later")
    return path


def debug(path, debugger=None, breakpoint=None):
    if breakpoint and not re.fullmatch(r"(?:[A-Za-z_.$][A-Za-z0-9_.$]*|0x[0-9A-Fa-f]+)", breakpoint):
        raise FormatError("Breakpoint must be a function name or hexadecimal address")
    debugger = debugger_path(debugger)
    if Path(debugger).stem.lower() == "cdb":
        location = breakpoint or "@$exentry"
        if breakpoint and not breakpoint.startswith("0x"):
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", path.stem):
                raise FormatError("a named CDB breakpoint requires a plain executable filename")
            location = path.stem + "!" + breakpoint
        command = f"bp {location}; g; r; db @$ip L10; u @$ip L8; q"
        subprocess.run([debugger, "-sins", "-y", ".", "-c", command, path.resolve()], check=True)
        return
    version = subprocess.check_output([debugger, "--version"], text=True, errors="replace").splitlines()
    match = re.match(r"GNU gdb(?: \([^)]*\))*\s+(\d+)\.(\d+)", version[0]) if version else None
    if not match or tuple(map(int, match.groups())) < (8, 1):
        raise FormatError("debugging requires GDB 8.1 or later")
    commands = ["starti"] if not breakpoint else [
        "break " + ("*" if breakpoint.startswith("0x") else "") + breakpoint, "run"]
    commands += ["info registers", "x/16bx $pc", "x/8i $pc"]
    args = [debugger, "--batch", "--nx"]
    for command in commands:
        args += ["-ex", command]
    subprocess.run([*args, path.resolve()], check=True)
