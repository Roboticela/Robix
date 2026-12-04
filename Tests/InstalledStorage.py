"""Exercise isolation, visibility, integrity, and package usage reporting."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Formats import FormatError
from PackageStore import Store, bundle, local_versions, package_location, usage_report


def rejects(action, message):
    try:
        action()
    except FormatError as error:
        assert message in str(error), error
    else:
        raise AssertionError(message)


def verify(work):
    work.mkdir()
    root = work / "Installed"
    project = work / "App.rxp"
    project.write_text('Project App { Dependency "Acme.Tools" { Requested = "1.0.0"; } }', encoding="ascii")
    store = Store(root, ROOT / "Packages/Builtin", project, {})
    name = "Acme.Tools"

    def package(version, value):
        return bundle(name, version, (f'Package {name} Version "{version}" Edition "1";\n'
                                     f'Function Value(): Int32 {{ Return {value}; }}').encode(),
                      f'Package Tools {{ Entry = "Package.rx"; Version = "{version}"; }}'.encode())

    first = store.install(package("1.0.0", 1))
    second = store.install(package("2.0.0", 2))
    assert first == root / name / "1.0.0" and first != second
    assert store.install(package("1.0.0", 1)) == first
    rejects(lambda: store.install(package("1.0.0", 3)), "integrity mismatch")
    incomplete = root / name / "3.0.0"
    incomplete.mkdir()
    (incomplete / "Package.rx").write_bytes(package("3.0.0", 3).source)
    (root / name / ".Install-Interrupted").mkdir()
    assert local_versions(root, name) == ["2.0.0", "1.0.0"]
    rejects(lambda: store.install(package("3.0.0", 3)), "incomplete")
    rejects(lambda: package_location(root, "../Other.Tools", "1.0.0"), "portable")
    rejects(lambda: package_location(root, "CON.Tools", "1.0.0"), "portable")
    rejects(lambda: package_location(root, name, "01.0.0"), "canonical")
    assert [row["Status"] for row in usage_report(root, [project])] == ["Unreferenced", "Referenced"]
    assert first.is_dir() and second.is_dir()
    installation = work / "Distribution"
    (installation / "Shared").mkdir(parents=True)
    (installation / "Shared/Distribution.json").write_text("{}", encoding="ascii")
    forbidden = installation / "Library/User"
    invalid_store = Store(forbidden, ROOT / "Packages/Builtin", project, {})
    rejects(lambda: invalid_store.install(package("1.0.0", 1)), "outside the Robix installation's Library")
    assert not forbidden.exists()


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
    print("Installed versions, atomic staging, conflicts, and usage policy passed")
