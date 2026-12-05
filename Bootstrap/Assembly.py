"""Native assembler, debugger and emulator integration for Robix."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from Formats import FormatError
import Targets

SOURCES = {".s", ".asm"}
DIALECTS = ("Gnu", "Masm")
NATIVE_SUFFIX = ".exe" if os.name == "nt" else ""


def host_target():
    return subprocess.check_output(["clang", "-dumpmachine"], text=True).strip()


def assembler_command(source, obj, target, dialect, pe_coff):
    if dialect == "Gnu":
        return ["clang", "-target", target, "-x", "assembler", "-c", source.resolve(), "-o", obj]
    if dialect != "Masm":
        raise FormatError(f"Assembly005: unknown assembler dialect {dialect}")
    architecture = target.split("-", 1)[0]
    if not pe_coff or architecture not in {"x86_64", "i386", "i686"}:
        raise FormatError("Assembly005: Masm requires an x86 Windows target")
    tool = shutil.which("llvm-ml")
    if not tool:
        raise FormatError("Assembly005: Masm requires llvm-ml on PATH")
    width = "--m64" if architecture == "x86_64" else "--m32"
    return [tool, width, "/c", "/Fo", obj, source.resolve()]


def assemble(source, output, *, emit="object", target=None, dialect="Gnu",
             trusted=False, entry_point=None, linker_script=None, freestanding=False, verify_artifact=None,
             link=None, image_format="Raw"):
    if not trusted:
        raise FormatError("assembly requires --TrustedAssembly")
    if link is None:
        def link(command):
            subprocess.run(command, check=True)
    if source.suffix.lower() not in SOURCES:
        raise FormatError("assembly source requires .s or .asm")
    if not source.is_file():
        raise FormatError(f"assembly source does not exist: {source}")
    if target and not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", target):
        raise FormatError("Target must be a target triple")
    if entry_point and not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.$]*", entry_point):
        raise FormatError("EntryPoint must be an assembler symbol")
    named = Targets.identify(target) if target else None
    selected = named.triple if named else target or host_target()
    descriptor = named or Targets.identify(selected)
    pe_coff = named.object_format == "COFF" if named else ("windows" in selected or "mingw" in selected)
    raw = emit in {"raw", "image"}
    executable = emit == "executable" or raw
    if raw and (not freestanding or not entry_point):
        raise FormatError("assembly raw and image output requires Freestanding and an EntryPoint")
    if image_format != "Raw" and (emit != "image" or pe_coff):
        raise FormatError("ImageFormat IntelHex requires a freestanding ELF image output")
    if not executable and entry_point:
        raise FormatError("assembly EntryPoint requires an executable output")
    if executable and not raw:
        suffixes = {"", ".exe", ".elf", ".out"}
    elif descriptor and emit in {"static", "shared", "raw", "image"}:
        suffixes = {Targets.artifact_suffix(emit, descriptor)}
        if emit == "shared" and not pe_coff and Targets.elf_shared_filename(output.name):
            suffixes.add(output.suffix.lower())
    elif emit == "object":
        suffixes = {".o", ".obj"}
    else:
        raise FormatError("assembly output requires a supported target and native artifact kind")
    if output.suffix.lower() not in suffixes:
        raise FormatError(f"assembly {emit} output requires a matching native destination")
    if linker_script and (not executable or pe_coff or "darwin" in selected or
                          not linker_script.is_file()):
        raise FormatError("assembly LinkerScript requires an existing script and ELF executable output")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        temp = Path(tmp)
        obj = temp / "module.o"
        artifact = obj
        result = subprocess.run(assembler_command(source, obj, selected, dialect, pe_coff),
                                capture_output=True, encoding="utf-8", errors="replace")
        if result.returncode:
            details = "\n".join(part.strip() for part in (result.stderr, result.stdout) if part.strip())
            raise FormatError(f"Assembly006: {source}: assembler failed\n{details}".rstrip())
        if result.stderr:
            print(result.stderr, end="", file=sys.stderr)
        if emit == "static":
            artifact = temp / output.name
            subprocess.run(["llvm-ar", "rcsD", artifact, obj], check=True)
        elif emit == "shared":
            artifact = temp / output.name
            import_library = temp / (output.stem + ".Import.lib")
            flags = (["-Wl,/noentry", "-Xlinker", f"/implib:{import_library}"] if pe_coff else
                     ["-Xlinker", "-soname", "-Xlinker", output.name])
            link(["clang", "-target", selected, obj, "-shared", "-nostdlib", "-fuse-ld=lld",
                  *flags, "-o", artifact])
            if verify_artifact and descriptor:
                verify_artifact(artifact, descriptor, "Shared")
            if pe_coff and import_library.is_file():
                if verify_artifact and descriptor:
                    verify_artifact(import_library, descriptor, "Import")
                destination = output.with_name(import_library.name)
                if destination.is_symlink():
                    raise FormatError(f"assembly import library would overwrite a link: {destination}")
                os.replace(import_library, destination)
        elif executable:
            artifact = temp / ("program" + (".exe" if pe_coff else ""))
            flags = ["-fuse-ld=lld"]
            if entry_point:
                flags += Targets.entry_linker_options(pe_coff, entry_point, raw=raw)
            elif not Targets.same(selected, host_target()):
                raise FormatError("foreign assembly executable requires --EntryPoint")
            if linker_script:
                flags += Targets.linker_arguments("-T", linker_script.resolve())
            command = (Targets.bare_metal_link(descriptor, [obj], artifact, entry_point, linker_script)
                       if descriptor and descriptor.environment == "Freestanding" and entry_point else
                       ["clang", "-target", selected, obj, *flags, "-o", artifact])
            link(command)
            if freestanding or (descriptor and descriptor.environment == "Freestanding"):
                Targets.check_freestanding(artifact, pe_coff)
            if raw:
                if verify_artifact and descriptor:
                    verify_artifact(artifact, descriptor, "Executable")
                image = temp / output.name
                Targets.raw_image(artifact, image, pe_coff, image_format)
                artifact = image
        if verify_artifact and descriptor and not raw and emit != "shared":
            verify_artifact(artifact, descriptor, emit.capitalize())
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


def disassemble(path, dialect=None):
    tool = shutil.which("llvm-objdump")
    if not tool:
        raise FormatError("Assembly007: disassembly requires llvm-objdump on PATH")
    if not path.is_file():
        raise FormatError(f"Assembly007: native artifact does not exist: {path}")
    flags = [f"--x86-asm-syntax={dialect.lower()}"] if dialect else []
    subprocess.run([tool, "-d", *flags, path.resolve()], check=True)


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
