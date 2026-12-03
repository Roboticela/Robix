"""Exercise trust boundaries through the compiler and the managed build CLI."""
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    def run(*args, status=0, env=None):
        result = subprocess.run(args, env=env, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
        return result

    def command(*args, **kwargs):
        return run(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, *args, **kwargs)

    def write(path, source):
        path = work / path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source, encoding="ascii")
        return path

    compiler = build / ("Robixc" + EXT)
    interpreter = build / ("Robix" + EXT)
    source = write("Source/Foreign.rx", "Extern Function Read(value: Int32): Int32;\n"
                   "Function Main(): Int32 { Return Read(42); }\n")
    assert "requires Unsafe" in run(compiler, source, "--Verify", status=1).stderr
    assert "requires Unsafe" in run(interpreter, source, status=1).stderr
    source.write_text("Extern Function Read(value: Int32): Int32;\nForeignContract Read = ThreadSafe;\n"
                      "Function Main(): Int32 { Return Read(42); }\n")
    run(compiler, source, "--Verify")
    source.write_text(source.read_text().replace("ThreadSafe", "CallerSynchronized"))
    assert "requires Unsafe" in run(compiler, source, "--Verify", status=1).stderr
    source.write_text(source.read_text().replace("Return Read(42)", "Return Unsafe(Read(42))"))
    run(compiler, source, "--Verify")
    source.write_text("Extern Function Read(value: Ptr): Int32;\nForeignContract Read = ThreadSafe;\n")
    assert "scalar Extern" in run(compiler, source, "--Verify", status=1).stderr

    ir = write("Source/Program.ll", "define i32 @main() { ret i32 0 }\n")
    assert "requires --TrustIR" in run(interpreter, "--RunIR", ir, status=1).stderr
    run(interpreter, "--RunIR", "--TrustIR", ir)

    packages = work / "Packages"
    header = 'Package Acme.Policy Version "1.0.0" Edition "1";\nExtension Contract(NoAllocation, NoOwnership);\n'
    package = write("Packages/Acme/Policy.rx", header + "Extension Privileged;\nValidator Budget = StackLimit(4096);\n")
    source.write_text("Import Acme.Policy; Function Main(): Int32 { Return 0; }")
    assert "Package007" in run(compiler, source, "--PackageRoot", packages, "--Verify", status=1).stderr
    run(compiler, source, "--PackageRoot", packages, "--TrustPackage", "Acme.Policy", "--Verify")
    package.write_text(header + "Validator Blocked = Network;\n")
    assert "unsupported declarative validator" in run(compiler, source, "--PackageRoot", packages, "--Verify", status=1).stderr
    package.write_text(header + "".join(f"Syntax Alias{index} = If;\n" for index in range(129)))
    assert "extension limit exceeds 128" in run(compiler, source, "--PackageRoot", packages, "--Verify", status=1).stderr

    secret = "RobixTestCredentialValue"
    env = {**os.environ, "ROBIX_REDACT": "FIXTURE_VALUE", "FIXTURE_VALUE": secret}
    task = write("Task/Generate.py", "import os\nfrom pathlib import Path\n"
                 "assert 'FIXTURE_VALUE' not in os.environ\n"
                 f"print({secret!r})\n"
                 "Path(os.environ['ROBIX_TASK_OUTPUT']).write_text('done')\n")
    manifest = write("Task/App.rxp", 'Project App { Task Generate { Command = "python"; Argument = "Generate.py"; '
                     'Input = "Generate.py"; Output = "Marker.txt"; } }')
    assert "--TrustBuild" in command("build", manifest, "--TrustPackage", "Acme.Policy", status=1).stderr
    marker = task.parent / "Build/Marker.txt"
    assert not marker.exists()
    assert "--TrustBuild" in command("build", manifest, "--TrustBuild", source, status=1).stderr
    allowed = command("build", manifest, "--TrustBuild", manifest, env=env)
    assert marker.read_text() == "done" and "[redacted]" in allowed.stdout and secret not in allowed.stdout
    assert "--TrustBuild" in command("build", manifest, status=1).stderr
    report = write("Report/App.rxp", f'Project {secret} {{}}')
    assert secret not in command("check", report, "--Report", env=env).stdout
    assert secret not in (report.parent / "Build/Reports/App.json").read_text()
    source.write_text(f"Function Main(): Int32 {{ Return {secret}; }}")
    diagnostic = run(compiler, source, "--Verify", "--Json", status=1, env=env)
    assert secret not in diagnostic.stderr and "[redacted]" in diagnostic.stderr

    author = write("Author/Tools.rxp", 'Package Tools { Version = "1.0.0"; Entry = "Tools.rx"; }')
    write("Author/Tools.rx", 'Package Acme.Tools Version "1.0.0" Edition "1";\n'
          "Function Read(): Int32 { Return 42; }\n")
    key = work / "Key"
    run("ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", key)
    public_key = " ".join(key.with_suffix(".pub").read_text().split()[:2])
    repository = work / "Repository"
    installed = work / "Installed"
    command("publish", author, "--Versioned", "--Repository", repository, "--SigningKey", key)
    write("Consumer/Main.rx", "Import Acme.Tools; Function Main(): Int32 { Return Acme.Tools.Read(); }\n")
    application = write("Consumer/App.rxp", 'Project App { Entry = "Main.rx"; '
                        f'Repository Local {{ Location = "../Repository"; SigningKey = {json.dumps(public_key)}; }} '
                        'Dependency "Acme.Tools" { Requested = "1.0.0"; Source = "Local"; } }')
    command("restore", application, "--InstalledRoot", installed)
    command("build", application, "--InstalledRoot", installed)
    signature = installed / "Acme.Tools/1.0.0/Package.sig"
    original = signature.read_bytes()
    signature.write_bytes(b"invalid detached signature")
    assert "invalid package signature" in command("build", application, "--InstalledRoot", installed, status=1).stderr
    signature.unlink()
    assert "missing package signature" in command("build", application, "--InstalledRoot", installed, status=1).stderr
    signature.write_bytes(original)
    staged_source = signature.with_name("Package.rx")
    staged_source.write_bytes(staged_source.read_bytes().replace(b"42", b"37"))
    assert "invalid package signature" in command("build", application, "--InstalledRoot", installed, status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 23 native, extension, build, package signature and redaction boundaries passed")
