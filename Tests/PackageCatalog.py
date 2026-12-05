"""Verify package manifests, ownership, dependency layers, and frontend deferrals."""
from copy import deepcopy
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
import BuiltinCatalog
import Components
from Formats import FormatError, load
import Layout
import Packages


def rejects(action, message):
    try:
        action()
    except FormatError as error:
        assert message in str(error), error
    else:
        raise AssertionError(f"expected {message}")


def verify_author_namespace(build, work):
    package = work / "Author"
    package.mkdir()
    source = package / "Tools.rx"
    manifest = package / "Tools.rxp"
    manifest.write_text('Package Tools { Entry = "Tools.rx"; Version = "1.0.0"; }', encoding="ascii")
    publish = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "publish", manifest]
    for index, mode in enumerate(((), ("--Versioned",))):
        repository = work / f"Repository{index}"
        command = [*publish, "--Repository", repository, *mode]
        for author in ("Robix", "rObix", "Vendor.Robix"):
            source.write_text(f'Package {author}.Tools Version "1.0.0" Edition "1";\n'
                              'Function Answer(): Int32 { Return 42; }', encoding="ascii")
            result = subprocess.run(command, capture_output=True, text=True, timeout=45)
            if author == "Vendor.Robix":
                assert result.returncode == 0 and "Vendor.Robix.Tools" in result.stdout, result.stderr
            else:
                assert result.returncode == 1 and "namespace" in result.stderr, result.stderr
                assert not repository.exists()


def verify(build, work):
    work.mkdir()
    builtin = ROOT / "Packages/Builtin"
    seed = Layout.tool(build, "Seed")
    rows, files = Packages.builtin_snapshot(builtin, seed)
    catalog = {entry["Name"]: entry for entry in rows}
    domains = ("Concurrency Network Serialization Security Database Application Web Mathematics Physics Science "
               "Media Simulation Robotics ArtificialIntelligence Graphics Gaming UserInterface").split()
    assert {entry["Name"] for entry in rows if entry["Layer"] == "Domain"} == {"Robix." + name for name in domains}
    assert all(not (builtin / ("Robix." + name)).exists() for name in domains)
    assert catalog["Robix.UserInterface"]["Status"] == "Deferred"
    assert catalog["Robix.Graphics"]["RequiresFrontend"] == {"DeclarativeScenes": ".rx3d"}
    assert catalog["Robix.Gaming"]["Capabilities"]["GameLoop"] == "Reserved"
    assert catalog["Robix.Systems"]["Execution"]["Freestanding"] == "Unavailable"
    assert catalog["Robix.Assembly"]["PlatformLibraries"]["Freestanding"] == "None"
    assert catalog["Robix.Hardware"]["Capabilities"]["Abstractions.Devices"] == "Reserved"
    assert catalog["Robix.Interop"]["Capabilities"]["ABI.C"] == "Available"

    definitions = Components.check_package_ownership(ROOT, rows)
    assert definitions["Robix.Compiler.IR.Types"]["Anchor"] == "ValueType"
    assert definitions["Robix.Projects.BuildGraph"]["Anchor"] == "schedule"
    assert definitions["Robix.Development.Formatting"]["Anchor"] == "format_source"
    release = work / "Release"
    release.mkdir()
    for relative in files:
        output = release / relative
        output.parent.mkdir(exist_ok=True)
        shutil.copy2(builtin / relative, output)
    assert Packages.catalog(release, development=False) == rows
    for entry in rows:
        name = entry["Name"]
        if entry.get("Directory") == "Development":
            assert load(builtin / name / f"{name}.rxp")["Kind"] == "Package"
            assert not (release / name).exists()

    for name, changes, message in (
        ("Robix.Compiler", {"AllowedDependencies": ["Robix.Development"]}, "crosses"),
        ("Robix.Projects", {"AllowedDependencies": ["Robix.Development"]}, "cyclic"),
        ("Robix.Core", {"AllowedDependencies": ["Robix.Hardware"]}, "dependency-free"),
        ("Robix.Graphics", {"RequiresFrontend": {"Rendering": ".rxu"}}, "deferred capabilities"),
        ("Robix.Web", {"Directory": "Development"}, "when implementation begins"),
    ):
        fixture = deepcopy(rows)
        next(entry for entry in fixture if entry["Name"] == name).update(changes)
        rejects(lambda: BuiltinCatalog.check_layers(fixture), message)

    fixture = work / "Builtin"
    shutil.copytree(builtin, fixture)
    core = fixture / "Robix.Core/Core.rx"
    header, rest = core.read_text(encoding="utf-8").split("\n", 1)
    core.write_text(header + "\nImport Robix.Hardware;\n" + rest, encoding="utf-8")
    rejects(lambda: Packages.builtin_snapshot(fixture, seed), "outside the declared")
    unpublished = work / "Unpublished.rx"
    unpublished.write_text("Import Robix.Collections; Function Main(): Int32 { Return 0; }", encoding="ascii")
    for driver in ("Robix", "Robixc"):
        tool = Layout.tool(build, driver)
        result = subprocess.run([tool, unpublished, "--Verify"], capture_output=True, text=True, timeout=30)
        assert result.returncode == 1 and "Package005" in result.stderr, result.stderr
        for extension in (".rxu", ".rx3d"):
            pending = work / ("Pending" + extension)
            pending.write_text("Function Main(): Int32 { Return 0; }", encoding="ascii")
            result = subprocess.run([tool, pending, "--Verify"], capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and "reserved" in result.stderr.lower(), result.stderr
    verify_author_namespace(build, work)


if __name__ == "__main__":
    verify(*(Path(value).resolve() for value in sys.argv[1:]))
    print("Package ownership, layering, native capability policy, and frontend deferrals passed")
