"""Check canonical output hierarchy, profile isolation, and safe cleaning."""
from pathlib import Path
from argparse import Namespace
from concurrent.futures import ThreadPoolExecutor
import subprocess
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import Layout
import Build
import Cache
from Project import file_hash


def verify(build, work):
    work.mkdir()
    marker_area = work / "ConcurrentMarker"
    with ThreadPoolExecutor(max_workers=8) as jobs:
        list(jobs.map(Layout.prepare_area, [marker_area] * 32))
    assert {entry.name for entry in marker_area.iterdir()} == {Layout.BUILD_MARKER}
    assert (marker_area / Layout.BUILD_MARKER).read_text(encoding="ascii") == Layout.BUILD_MARKER_TEXT
    target = Layout.host_folder()
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)

    def run(*command, status=0):
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (command, result.stdout, result.stderr)
        return result

    source = work / "Main.rx"
    source.write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    manifest = work / "Example.rxp"
    manifest.write_text('Project Example { Entry = "Main.rx"; }', encoding="ascii")
    area = work / "Build" / "Example" / target
    executable = Layout.binary_name("Example")
    run(*cli, "build", manifest)
    run(area / executable, status=42)
    run(*cli, "build", manifest, "--Profile", "Debug")
    debug = area / "Profiles/Debug"
    run(debug / executable, status=42)
    run(*cli, "build", manifest, "--Profile", "Release")
    release = area / "Profiles/Release"
    run(release / executable, status=42)
    for profile in ("Development", "Debug", "Release"):
        stamp = work / "Build/Cache/Linking/Example" / target / profile / "Artifact-Example.json"
        assert stamp.is_file()
    assert "Cached" in run(*cli, "build", manifest).stdout
    cache = work / "Build/Cache/Linking/Example" / target / "Development/Artifact-Example.json"
    cache.write_text(cache.read_text(encoding="utf-8").replace('"Output"', '"OutpuX"'), encoding="utf-8")
    assert "Built" in run(*cli, "build", manifest).stdout
    assert '"RecordsRemoved": 3' in run(*cli, "clean", manifest, "--Cache").stdout
    assert all((folder / executable).is_file() for folder in (area, debug, release)) and manifest.is_file()
    assert "Built" in run(*cli, "build", manifest).stdout
    initial = source.read_bytes()
    source.write_text("Function Main(): Int32 { Return True; }", encoding="ascii")
    forged = {"Output": file_hash(area / executable)}
    options = Namespace(jobs=1, installed_root=work / "Installed", profile=None, target=None,
                        trusted_builds=(), trusted_packages=(), no_cache=False)
    with patch.object(Cache, "read", return_value=forged):
        try:
            Build.project_operation(manifest, build, options)
        except subprocess.CalledProcessError:
            pass
        else:
            raise AssertionError("an existing native output bypassed the frontend verifier")
    assert file_hash(area / executable) == forged["Output"]
    source.write_bytes(initial)
    run(Layout.tool(build, "Robixc"), source, "--Emit", "Object")
    standalone = work / "Build" / "Main" / target
    assert (standalone / "Objects" / ("Main.obj" if target.startswith("Windows") else "Main.o")).is_file()
    run(*cli, "compile", source, "--Emit", "bitcode")
    assert (standalone / "LLVM/Main.bc").is_file()
    run(*cli, "compile", source, "--LinkMap")
    assert (standalone / "Symbols" / (Layout.binary_name("Main") + ".map")).is_file()
    for name in ("WindowsX64", "WindowsARM64", "LinuxX64", "LinuxARM64", "BedrockX64"):
        assert Layout.build_area(work, "Example", name).name == name

    authoritative = area / "Source.rx"
    authoritative.write_text("// Authoritative input", encoding="ascii")
    assert "non-generated" in run(*cli, "clean", manifest, status=1).stderr
    assert (area / executable).is_file() and authoritative.is_file()
    authoritative.unlink()
    run(*cli, "clean", manifest)
    assert not (area / executable).exists() and (debug / executable).is_file()
    assert source.is_file() and manifest.is_file()
    run(*cli, "build", manifest)
    run(area / executable, status=42)
    run(*cli, "clean", source)
    assert not standalone.exists() and source.is_file()


if __name__ == "__main__":
    verify(*(Path(value).resolve() for value in sys.argv[1:]))
    print("Canonical build outputs, profile caches, and safe cleaning passed")
