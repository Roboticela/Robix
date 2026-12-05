"""Install, update, repair and uninstall a verified Robix release."""
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import tempfile
from contextlib import contextmanager

import Distribution
from Formats import FormatError
import Layout
from PackageStore import compatible
from Project import file_hash
import Release


STORE = Path("Packages/Installed")
RETAINED = Path("Packages/.RobixRetained")
RETAINED_CONTENT = b"Robix retained installation packages 1\n"


def fail_if_linked(path):
    if path.is_symlink() or path.resolve() != path:
        raise FormatError(f"Robix installation paths cannot contain links: {path}")


def plain_path(path):
    path = Path(os.path.abspath(path))
    for part in (*reversed(path.parents), path):
        fail_if_linked(part)
    return path


def root_path(explicit=None, system=False):
    home = Path.home().resolve()
    if explicit is None:
        if os.name == "nt":
            variable = "ProgramFiles" if system else "LOCALAPPDATA"
            if not os.environ.get(variable):
                raise FormatError(f"{variable} is unset. Select an installation root with --Root.")
            base = Path(os.environ[variable])
        elif system:
            base = Path("/opt")
        else:
            base = Path(os.environ.get("XDG_DATA_HOME") or home / ".local/share")
            if not base.is_absolute():
                base = home / ".local/share"
        explicit = base / "Robix"
    root = plain_path(explicit)
    checkout = Path(__file__).resolve().parents[1]
    if (root == root.parent or root == home or root in home.parents or
            root == checkout or root in checkout.parents or checkout in root.parents):
        raise FormatError(f"select a dedicated Robix installation root: {root}")
    return root


@contextmanager
def maintenance(root):
    lock = root.with_name(f".{root.name}.RobixMaintenance")
    try:
        lock.mkdir()
    except FileExistsError as error:
        raise FormatError(f"installation maintenance is already active or interrupted: {lock}") from error
    try:
        yield
    finally:
        lock.rmdir()


def read_inventory(root):
    path = root / Layout.MANIFEST
    fail_if_linked(root / "Shared")
    fail_if_linked(path)
    if not path.is_file():
        raise FormatError(f"incomplete or unrecognized Robix installation, missing {path}")
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict) or any(data.get(field) != Release.METADATA[field] for field in (
            "LayoutVersion", "LanguageEdition", "RuntimeAbi", "ManifestSchema")):
        raise FormatError("incompatible Robix installation metadata")
    if data.get("Target") != Layout.host_folder():
        raise FormatError("installation target does not match this host")
    inventory = data.get("Sha256")
    if not isinstance(inventory, dict) or not inventory:
        raise FormatError("invalid installation file inventory")
    for name, digest in inventory.items():
        path = PurePosixPath(name)
        if (len(path.parts) < 2 or path.parts[0] not in Layout.INSTALL_DIRECTORIES or
                path.as_posix() != name or ".." in path.parts or "\\" in name or ":" in name or
                name == Layout.MANIFEST or path.parts[:2] == STORE.parts or
                not isinstance(digest, str) or not re.fullmatch("[0-9a-f]{64}", digest)):
            raise FormatError(f"invalid installation inventory entry: {name}")
    return data


def check_tree(root, files, directories, *, check_hashes=True):
    for folder, subdirs, names in os.walk(root):
        parent = Path(folder)
        for name in subdirs + names:
            path = parent / name
            fail_if_linked(path)
            relative = path.relative_to(root)
            if name in subdirs and relative in directories:
                continue
            if name in names and relative in files and path.is_file():
                digest = files[relative]
                if not check_hashes or digest is None or file_hash(path) == digest:
                    continue
                raise FormatError(f"installation file is damaged: {relative}. Use --Repair.")
            raise FormatError(f"installation contains an unrelated entry: {relative}")
        if parent == root / STORE.parent and STORE.name in subdirs:
            subdirs.remove(STORE.name)


def inspect(root, *, repair=False):
    fail_if_linked(root)
    if not root.is_dir():
        raise FormatError(f"incomplete or unrecognized Robix installation: {root}")
    fail_if_linked(root / RETAINED.parent)
    fail_if_linked(root / RETAINED)
    if (root / RETAINED).is_file():
        check_tree(root, {RETAINED: None}, {STORE, STORE.parent})
        if (root / RETAINED).read_bytes() != RETAINED_CONTENT or not (root / STORE).is_dir():
            raise FormatError("invalid retained Robix package store")
        return None
    data = read_inventory(root)
    files = {Path(name): digest for name, digest in data["Sha256"].items()}
    files[Path(Layout.MANIFEST)] = None
    directories = {Path(name) for name in Layout.INSTALL_DIRECTORIES}
    directories.update({STORE, STORE.parent / "Builtin"})
    directories.update(parent for name in files for parent in name.parents)
    check_tree(root, files, directories, check_hashes=not repair)
    return data


def check_versions(old, new):
    versions = old.get("BuiltinPackages")
    if not isinstance(versions, dict):
        raise FormatError("invalid installed built-in package version inventory")
    for name, value in versions.items():
        current = new["BuiltinPackages"].get(name)
        if (not isinstance(value, str) or not isinstance(current, str) or
                not compatible(current, f"^{value}")):
            raise FormatError(f"incompatible built-in package version: {name} ({value} to {current})")


def publish(root, transaction, incoming, *, preserve):
    previous = transaction / "Previous"
    if not root.exists():
        incoming.rename(root)
        return
    previous_path = previous / STORE
    incoming_path = incoming / STORE if incoming else None
    moved_store = False
    root.rename(previous)
    try:
        if preserve and previous_path.is_dir():
            incoming_path.rmdir()
            previous_path.rename(incoming_path)
            moved_store = True
        if incoming:
            incoming.rename(root)
    except OSError:
        try:
            if moved_store:
                incoming_path.rename(previous_path)
            previous.rename(root)
        except OSError as error:
            raise FormatError(f"installation rollback requires recovery from {transaction}") from error
        raise
    try:
        shutil.rmtree(previous)
    except OSError as error:
        raise FormatError(f"the installation was switched, but cleanup needs attention at {previous}: {error}") from error


@contextmanager
def staging(root):
    folder = Path(tempfile.mkdtemp(prefix=f".{root.name}.Robix-", dir=root.parent))
    try:
        yield folder
    finally:
        # A transaction that could not roll back still holds the prior installation.
        if not (folder / "Previous").exists():
            shutil.rmtree(folder)


def install(source, root, *, update=False, repair=False):
    source = plain_path(source)
    if source == root or source in root.parents or root in source.parents:
        raise FormatError("the release and installation must use separate roots")
    inspect(source)
    manifest = Distribution.verify(source)
    if manifest["Target"] != Layout.host_folder():
        raise FormatError("the release target does not match this host")
    if any((source / STORE).iterdir()):
        raise FormatError("install from a staged release with an empty Packages/Installed")
    root.parent.mkdir(parents=True, exist_ok=True)
    with maintenance(root):
        if root.exists():
            old = inspect(root, repair=repair)
            if old is not None:
                if not (update or repair):
                    raise FormatError("Robix is already installed. Use --Update or --Repair.")
                check_versions(old, manifest)
                if update:
                    try:
                        Distribution.verify(root, compatible_release=True)
                    except (OSError, ValueError) as error:
                        raise FormatError(f"incomplete or damaged Robix installation. Use --Repair. {error}") from error
                    if Release.version_key(manifest["ToolchainRelease"]) < Release.version_key(old["ToolchainRelease"]):
                        raise FormatError("the replacement toolchain release is older than the installed release")
                if repair and old != manifest:
                    raise FormatError("repair requires the original staged Robix release")
        elif update or repair:
            raise FormatError(f"incomplete Robix installation, missing root: {root}")
        with staging(root) as transaction:
            candidate = transaction / "Incoming"
            shutil.copytree(source, candidate)
            if Distribution.verify(candidate) != manifest or any((candidate / STORE).iterdir()):
                raise FormatError("the staged release changed during the copy")
            inspect(candidate)
            publish(root, transaction, candidate, preserve=True)


def uninstall(root, *, remove_packages=False):
    if not root.is_dir():
        raise FormatError(f"incomplete Robix installation, missing root: {root}")
    with maintenance(root):
        old = inspect(root)
        if old is None and not remove_packages:
            return
        if remove_packages:
            for folder, subdirs, names in os.walk(root / STORE):
                for name in subdirs + names:
                    fail_if_linked(Path(folder) / name)
        with staging(root) as transaction:
            retained = None
            if not remove_packages and (root / STORE).is_dir() and any((root / STORE).iterdir()):
                retained = transaction / "Retained"
                (retained / STORE).mkdir(parents=True)
                (retained / RETAINED).write_bytes(RETAINED_CONTENT)
            publish(root, transaction, retained, preserve=retained is not None)
