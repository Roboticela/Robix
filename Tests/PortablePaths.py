"""Verify project, package, and native driver paths across supported hosts."""
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Formats import FormatError, checked_names, project_files
import Layout


def verify(build, work):
    work.mkdir()
    project = work / "Unicode \u6771\u4eac"
    source = project / "Source Files"
    source.mkdir(parents=True)
    entry = source / "Main \u00e9.rx"
    entry.write_text("Import Robix.Core; Function Main(): Int32 { Return 42; }", encoding="ascii")
    manifest = project / "Portable.rxp"
    manifest.write_text('Project Portable { Entry = "Source Files\\\\Main \u00e9.rx"; }', encoding="utf-8")
    cli = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build]

    def run(*command, status=0):
        result = subprocess.run(command, cwd=work, capture_output=True, timeout=60)
        assert result.returncode == status, (command, result.stdout, result.stderr)
        return result

    run(*cli, "interpret", manifest.relative_to(work), status=42)
    run(Layout.tool(build, "Robix"), entry, status=42)
    run(Layout.tool(build, "Robixc"), entry.relative_to(work))
    name = Layout.binary_name(entry.stem)
    run(source / "Build" / entry.stem / Layout.host_folder() / name, status=42)
    assert b"cannot open source" in run(Layout.tool(build, "Robix"), source / "Missing.rx", status=1).stderr

    local = project / "Sources"
    local.mkdir()
    module = local / "Values.rx"
    module.touch()
    try:
        (local / "Loop").symlink_to(local, target_is_directory=True)
    except OSError:
        if os.name != "nt":
            raise
    assert project_files(project, {"SourceDirectory": ["Sources"]}, "Source") == [module]
    for names in (["Alpha.rx", "alpha.rx"], ["\u00e9.rx", "e\u0301.rx"]):
        try:
            checked_names(local, names)
        except FormatError as error:
            assert "colliding filenames" in str(error)
        else:
            raise AssertionError("portable filename collision was accepted")


if __name__ == "__main__":
    verify(*(Path(value).resolve() for value in sys.argv[1:]))
    print("Unicode paths, separators, identity, collisions and discovery passed")
