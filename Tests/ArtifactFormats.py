"""Check artifact formats and native loader staging through public commands."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Targets


def verify(build, work, managed_only=False):
    work.mkdir()
    target = Layout.host_folder()
    windows = target.startswith("Windows")
    assert Targets.package_artifact_name("Acme.Library", "WindowsARM64", "Static") == "Acme.Library.WindowsARM64.Static.lib"
    assert Targets.package_artifact_name("Acme.Library", "WindowsX64", "Import") == "Acme.Library.WindowsX64.Import.lib"
    assert Targets.package_artifact_name("Acme.Library", "LinuxARM64", "Object", "Reader") == "Acme.Library.Reader.LinuxARM64.o"
    assert Targets.package_artifact_name("Acme.Library", "LinuxX64", "Object", "Writer") == "Acme.Library.Writer.LinuxX64.o"
    source = work / "Program.rx"
    source.write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    managed = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "compile"]

    def run(*command, status=0):
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (command, result.stdout, result.stderr)
        return result.stdout

    for command, label in ((managed, "Managed"), ([Layout.tool(build, "Robixc")], "Native")):
        if managed_only and label == "Native":
            continue
        for ext, kind in ((".ll", "IR"), (".bc", "Bitcode"), (".s", "Assembly")):
            output = work / (label + ext)
            run(*command, source, output, "--Emit", kind.lower() if label == "Managed" else kind)
            assert output.stat().st_size
        run("llvm-dis", work / (label + ".bc"), "-o", work / (label + "Decoded.ll"))
        executable = work / Layout.binary_name(label)
        run(*command, source, executable, "--DebugInfo", "--LinkMap")
        assert executable.with_name(executable.name + ".map").stat().st_size
        assert "DW_TAG_subprogram" in run("llvm-dwarfdump", "--debug-info", executable)
        run(executable, status=42)

    assembler = work / "Answer.s"
    verify_command = managed[:-1] + ["verify-artifact"]
    archived = {}
    for name, architecture in (("WindowsX64", "X86_64"), ("WindowsARM64", "AARCH64"),
                               ("LinuxX64", "X86_64"), ("LinuxARM64", "AARCH64")):
        descriptor = Targets.identify(name)
        windows_target = descriptor.system == "Windows"
        instruction = "mov w0, #42" if architecture == "AARCH64" else "mov $42, %eax"
        code = f".text\n.globl Answer\nAnswer:\n  {instruction}\n  ret\n"
        if windows_target:
            code += '.section .drectve,"yn"\n.ascii " /export:Answer"\n'
        assembler.write_text(code, encoding="ascii")
        obj = work / ("Answer-" + name + Targets.artifact_suffix("object", descriptor))
        run(*managed, assembler, obj, "--Emit", "object", "--Target", name, "--TrustedAssembly")
        assert architecture.lower() in run("llvm-readobj", "--file-headers", obj).lower()
        executable = work / ("Entry-" + name + Targets.artifact_suffix("executable", descriptor, freestanding=True))
        run(*managed, assembler, executable, "--Emit", "executable", "--Target", name, "--TrustedAssembly",
            "--EntryPoint", "Answer")
        assert executable.read_bytes().startswith(b"MZ" if windows_target else b"\x7fELF")
        library = work / ("Shared-" + name + Targets.artifact_suffix("shared", descriptor))
        run(*managed, assembler, library, "--Emit", "shared", "--Target", name, "--TrustedAssembly")
        assert "IMAGE_FILE_DLL" in run("llvm-readobj", "--file-headers", library) if windows_target else (
            "SharedObject" in run("llvm-readobj", "--file-headers", library))
        archive = work / ("Static-" + name + Targets.artifact_suffix("static", descriptor))
        run(*managed, assembler, archive, "--Emit", "static", "--Target", name, "--TrustedAssembly")
        assert archive.read_bytes().startswith(b"!<arch>\n") and run("llvm-ar", "t", archive).strip() == "module.o"
        archived[name] = obj
        for path, kind in ((obj, "Object"), (executable, "Executable"), (library, "Shared"), (archive, "Static")):
            run(*verify_command, path, "--Target", name, "--Kind", kind)
        other_arch = ("Windows" if windows_target else "Linux") + ("ARM64" if name.endswith("X64") else "X64")
        for path, target_name, kind in ((obj, other_arch, "Object"), (executable, other_arch, "Executable"),
                                        (archive, other_arch, "Static"), (library, name, "Executable"),
                                        (executable, name, "Shared")):
            result = subprocess.run([*verify_command, path, "--Target", target_name, "--Kind", kind],
                                    capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and "Artifact001" in result.stderr, result.stderr

    assert Targets.artifact_suffix("executable", Targets.identify("LinuxX64")) == ""
    for target in ("LinuxX64", "WindowsX64"):
        descriptor = Targets.identify(target)
        assembler.write_text(".text\n.globl Answer\nAnswer:\n  mov $42, %eax\n  ret\n", encoding="ascii")
        raw = work / (target + Targets.artifact_suffix("raw", descriptor))
        run(*managed, assembler, raw, "--Emit", "raw", "--Target", target, "--TrustedAssembly",
            "--Runtime", "Freestanding", "--EntryPoint", "Answer")
        assert raw.read_bytes().startswith(bytes.fromhex("b8 2a 00 00 00 c3"))

    malformed = work / ("Malformed.obj" if windows else "Malformed.o")
    malformed.write_bytes(archived[target].read_bytes()[:22])
    rejected = subprocess.run([*verify_command, malformed, "--Target", target, "--Kind", "Object"],
                              capture_output=True, text=True, timeout=30)
    assert rejected.returncode == 1 and "Artifact001" in rejected.stderr
    preserved = work / Layout.binary_name("Preserved")
    preserved.write_bytes(b"previous output")
    wrong_target = ("Windows" if windows else "Linux") + ("ARM64" if target.endswith("X64") else "X64")
    rejected = subprocess.run([*managed, source, preserved, "--LinkObject", archived[wrong_target]],
                              capture_output=True, text=True, timeout=45)
    assert rejected.returncode == 1 and "Artifact001" in rejected.stderr
    assert preserved.read_bytes() == b"previous output"

    start = work / "Start.rx"
    start.write_text("Function Start(): Int32 { Return 42; }", encoding="ascii")
    image = work / "Start.img"
    run(*managed, start, image, "--Emit", "image", "--Runtime", "Freestanding", "--EntryPoint", "Robix.Start")
    assert image.stat().st_size

    c_source = work / "Native.c"
    c_source.write_text("int Answer(void) { return 42; }", encoding="ascii")
    loader = "Native.dll" if windows else "libNative.so"
    library = work / loader
    package_name = "Acme.Tools"
    payload = work / Targets.package_artifact_name(package_name, target, "Shared")
    command = ["clang", "-shared", c_source, "-o", library]
    import_record = ""
    if windows:
        stub = work / Targets.package_artifact_name(package_name, target, "Import")
        command += ["-fuse-ld=lld", "-Wl,/export:Answer", f"-Wl,/implib:{stub}"]
        import_record = (f'NativeArtifact Stub {{ File = "{stub.name}"; '
                         f'TargetName = "{target}"; Role = "Import"; }}')
    else:
        command += ["-fPIC", "-Wl,-soname," + loader]
    run(*command)
    if windows:
        run(*verify_command, stub, "--Target", target, "--Kind", "Import")
    library.rename(payload)
    source.write_text('@ExternalName("Answer") Extern Function Answer(): Int32; '
                      'Function Main(): Int32 { Unsafe { Return Answer(); } }',
                      encoding="ascii")
    manifest = work / "Tools.rxp"
    manifest.write_text(f'Package Tools {{ Entry = "Program.rx"; '
                        f'NativeArtifact Binary {{ File = "{payload.name}"; TargetName = "{target}"; '
                        f'Role = "Shared"; LoaderName = "{loader}"; }} {import_record} }}', encoding="ascii")
    linked = work / Layout.binary_name("Linked")
    run(*managed, manifest, linked)
    assert library.read_bytes() == payload.read_bytes()
    run(linked, status=42)

    package = work / "Tools.rx"
    package.write_text('Package Acme.Tools Version "1.0.0" Edition "1";\n'
                       'Function Value(): Int32 { Return 7; }', encoding="ascii")
    manifest.write_text(manifest.read_text(encoding="ascii").replace('Entry = "Program.rx";',
                       'Entry = "Tools.rx"; Version = "1.0.0";'), encoding="ascii")
    cli = managed[:-1]
    repository = work / "Repository"
    run(*cli, "publish", manifest, "--Repository", repository, "--Versioned")
    project = work / "Consumer.rxp"
    project.write_text('Project Consumer { Entry = "Program.rx"; Repository Local { Location = "Repository"; } '
                       'Dependency "Acme.Tools" { Source = "Local"; Requested = "1.0.0"; } }', encoding="ascii")
    installed = work / "Installed"
    run(*cli, "restore", project, "--InstalledRoot", installed)
    output = work / "Run"
    output.mkdir()
    linked = output / Layout.binary_name("Consumer")
    run(*managed, project, linked, "--InstalledRoot", installed)
    assert (output / loader).read_bytes() == payload.read_bytes()
    run(linked, status=42)


if __name__ == "__main__":
    verify(Path(sys.argv[1]), Path(sys.argv[2]), managed_only="--ManagedOnly" in sys.argv[3:])
    print("Native formats, target naming, debug maps, and loader staging passed")
