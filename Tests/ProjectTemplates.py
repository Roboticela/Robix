"""Exercise generated project layout and discovery through the managed toolchain."""
from pathlib import Path
import json
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout


def verifier(build, work):
    work.mkdir()
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]

    def run(*args, status=0, cwd=work, stdin=None):
        result = subprocess.run([*cli, *args], cwd=cwd, capture_output=True, text=True, input=stdin, timeout=90)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    return run


def project_standards(build, work):
    run = verifier(build, work)
    run("new", "Example", "--Assets", "--Tools")
    root = work / "Example"
    manifest = root / "Example.rxp"
    assert {"Example.rxp", "Source", "Assets", "Tools"} <= {entry.name for entry in root.iterdir()}
    assert (root / "Source/Main.rx").is_file()
    assert not any((root / name).exists() for name in ("Build", "Packages", "Robix.lock", "Dependencies.json"))
    misnamed = root / "Alias.rxp"
    manifest.rename(misnamed)
    assert "Example.rxp" in run("check", misnamed, status=1).stderr
    misnamed.rename(manifest)

    separate = work / "Custom"
    (separate / "Code").mkdir(parents=True)
    (separate / "Checks").mkdir()
    (separate / "Code/Main.rx").write_text("Function Main(): Int32 { Return Answer(); }", encoding="ascii")
    (separate / "Code/Values.rx").write_text("Function Answer(): Int32 { Return 42; }", encoding="ascii")
    (separate / "Code/Ignored.test.rx").write_text("expected invalid source", encoding="ascii")
    (separate / "Checks/Smoke.test.rx").write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    custom = separate / "Custom.rxp"
    custom.write_text('Project Custom { Layout = "Standard"; Entry = "Code/Main.rx"; '
                      'SourceDirectory = "Code"; TestDirectory = "Checks"; }', encoding="ascii")
    run("interpret", custom, status=42)
    run("interpret", separate / "Code/Main.rx", status=42)
    assert "Smoke.test.rx" in run("test", custom).stdout
    original = custom.read_text(encoding="ascii")
    custom.write_text(original.replace('TestDirectory = "Checks"', 'TestDirectory = "../Outside"'), encoding="ascii")
    assert "inside the project" in run("check", custom, status=1).stderr
    custom.write_text(original, encoding="ascii")
    standalone = work / "Loose"
    standalone.mkdir()
    (standalone / "Main.rx").write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    suite = standalone / "Solo.test.rx"
    suite.write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    run("interpret", standalone / "Main.rx", status=42)
    assert "Solo.test.rx" in run("test", suite).stdout
    assert "Solo.test.rx" in run("test", standalone).stdout
    assert not list(standalone.glob("*.rxp"))


def application(build, work):
    run = verifier(build, work)
    run("new", "ConsoleApp")
    root = work / "ConsoleApp"
    manifest = root / "ConsoleApp.rxp"
    info = json.loads(run("check", manifest).stdout)
    assert info["Category"] == "Application" and info["ProjectKind"] == "Console"
    assert "Main.test.rx" in run("test", manifest).stdout
    run("build", manifest)
    app = root / "Build/ConsoleApp" / Layout.host_folder() / Layout.binary_name("ConsoleApp")
    assert subprocess.run([app], check=False).returncode == 0
    existing = root / "Source/Main.rx"
    original = existing.read_bytes()
    assert "empty" in run("new", "ConsoleApp", status=1).stderr
    assert existing.read_bytes() == original
    current = work / "Here"
    current.mkdir()
    run("new", ".", "--NoTests", cwd=current)
    assert (current / "Here.rxp").is_file() and not (current / "Tests").exists()
    run("new", stdin="Prompted\n")
    assert (work / "Prompted/Prompted.rxp").is_file()
    assert "cancelled" in run("new", stdin="", status=1).stderr
    catalog = json.loads(run("new", "--Templates").stdout)["Application"]
    for kind in ("Network", "Window"):
        assert catalog[kind]["Status"] == "Reserved"
        assert "reserved" in run("new", kind, "--Kind", kind, status=1).stderr
        assert not (work / kind).exists()


def canvas(build, work):
    run = verifier(build, work)
    run("new", "CanvasApp", "--Category", "Canvas")
    root = work / "CanvasApp"
    manifest = root / "CanvasApp.rxp"
    assert {path.name for path in root.iterdir()} == {"CanvasApp.rxp", "Main.rx"}
    assert "Import" not in (root / "Main.rx").read_text(encoding="ascii")
    contents = manifest.read_text(encoding="ascii")
    (root / "Numbers.rx").write_text("Function Answer(): Int32 { Return 42; }", encoding="ascii")
    (root / "Main.rx").write_text("Function Main(): Int32 { Return Answer(); }", encoding="ascii")
    (root / "Separate.test.rx").write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
    run("interpret", manifest, status=42)
    source = root / "Source"
    source.mkdir()
    (root / "Numbers.rx").rename(source / "Numbers.rx")
    manifest.write_text(contents.replace('SourceDirectory = ".";', 'SourceDirectory = "Source";').replace(
        "\n}", '\n    Dependency "Robix.Core" { Requested = "1.0.0"; }\n}'), encoding="ascii")
    project_files = {path.relative_to(root) for path in root.rglob("*") if path.is_file()}
    run("restore", manifest)
    assert {path.relative_to(root) for path in root.rglob("*") if path.is_file()} == project_files
    assert 'Resolved = "1.0.0"' in manifest.read_text(encoding="ascii")
    assert 'Integrity = "sha256:' in manifest.read_text(encoding="ascii")
    run("interpret", manifest, status=42)
    assert "Dependency" in manifest.read_text(encoding="ascii") and not (root / "Packages").exists()


def bedrock(build, work):
    run = verifier(build, work)
    catalog = json.loads(run("new", "--Templates").stdout)["Bedrock"]
    expected = {"Kernel", "OS", "BIOS", "Driver", "Bootloader", "Firmware"}
    assert catalog.keys() == expected
    target = Layout.host_folder()
    for kind, entry in catalog.items():
        name = "Demo" + kind
        run("new", name, "--Category", "Bedrock", "--Kind", kind)
        root = work / name
        manifest = root / (name + ".rxp")
        config = json.loads(run("check", manifest).stdout)
        assert all((root / folder).is_dir() for folder in entry["Folders"])
        assert config["Runtime"] == "Freestanding" and config["Allocator"] == "None"
        assert "Import " not in (root / "Source/Main.rx").read_text(encoding="ascii")
        assert not (root / "Build").exists()
        if entry["Status"] == "Reserved":
            assert "reserved Bedrock scaffold" in run("build", manifest, status=1).stderr
            assert not (root / "Build").exists()
            continue
        run("build", manifest, "--Target", target)
        output = root / "Build" / name / target
        native = output / (name + (".exe" if target.startswith("Windows") else ".elf"))
        raw = output / "Images" / (name + "Image.bin")
        assert native.stat().st_size and raw.stat().st_size
        if target.startswith("Windows"):
            imports = subprocess.check_output(["llvm-readobj", "--coff-imports", native], text=True)
            assert "Import {" not in imports
        else:
            symbols = subprocess.check_output(["llvm-nm", "--undefined-only", native], text=True)
            assert not symbols.strip()
        assert "Freestanding projects require native execution" in run("interpret", manifest, status=1).stderr

    kernel = work / "DemoKernel"
    manifest = kernel / "DemoKernel.rxp"
    contents = manifest.read_text(encoding="ascii")
    manifest.write_text(contents.replace('Robix.Start','Robix.Begin'), encoding="ascii")
    (kernel / "Source/Main.rx").write_text("Function Begin(): Int32 { Return 0; }", encoding="ascii")
    run("build", manifest)
    manifest.write_text(contents.replace('Allocator = "None";', 'Allocator = "External";'), encoding="ascii")
    entry = kernel / "Source/Main.rx"
    entry.write_text("""Extern Function Reserve(bytes: USize): Ptr?;
Extern Function Dispose(address: Ptr): Void;
Allocator Portable = Reserve, Dispose;
Function Start(): Int32 { Var cell = OwnWith(Portable, 42); Return ReadCell(cell); }
""", encoding="ascii")
    obj = kernel / "CustomAllocator.o"
    run("compile", manifest, obj, "--Emit", "object")
    assert obj.stat().st_size > 0
    runtime = kernel / "Native/Runtime" / target
    runtime.mkdir()
    native_allocator = runtime / "Allocator.c"
    native_allocator.write_text("""static long long Cell[8];
void *rx_Reserve(unsigned long long bytes) { return bytes <= sizeof Cell ? Cell : 0; }
void rx_Dispose(void *address) { (void)address; }
""", encoding="ascii")
    subprocess.run(["clang", "-ffreestanding", "-c", native_allocator, "-o", runtime / "Allocator.o"], check=True)
    configured = manifest.read_text(encoding="ascii").replace(
        'Allocator = "External";', f'Allocator = "External"; LinkObject = "Native/Runtime/{target}/Allocator.o";')
    manifest.write_text(configured, encoding="ascii")
    run("build", manifest)
    manifest.write_text(contents.replace('Allocator = "None";', 'Allocator = "System";'), encoding="ascii")
    assert "None or External allocator" in run("check", manifest, status=1).stderr


if __name__ == "__main__":
    build, work = (Path(value).resolve() for value in sys.argv[1:3])
    work.mkdir()
    project_standards(build, work / "Standards")
    application(build, work / "Application")
    canvas(build, work / "Canvas")
    bedrock(build, work / "Bedrock")
    print("Project discovery and Application, Canvas and Bedrock templates passed")
