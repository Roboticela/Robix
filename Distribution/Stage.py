"""Generate a relocatable release from a development bootstrap build."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from Distribution import DIRECTORIES, dependency_inventory, immutable_files, smoke, verify, version_info
from Formats import FormatError
import Layout
import Packages
import Release
from Project import file_hash
import Targets
import TargetSupport


def stage(output, bootstrap, builtin, scripts, target, llvm, minimal=False, cross=(), include_documentation=False):
    output = output.absolute()
    if output.exists() or output.is_symlink():
        raise FormatError(f"distribution destination already exists: {output}")
    if Layout.installed(bootstrap):
        raise FormatError("stage a distribution from a bootstrap build")
    hashes = json.loads((bootstrap / "Hashes.json").read_text(encoding="utf-8"))
    if (not isinstance(hashes, dict) or not isinstance(hashes.get("sha256"), dict) or hashes.get("llvm") != llvm or
            not isinstance(hashes.get("target"), str) or not Targets.same(hashes["target"], target.triple)):
        raise FormatError("bootstrap artifacts do not match the selected host toolchain")
    version = hashes.get("release")
    if not isinstance(version, dict) or version != Release.metadata(version.get("ReleaseChannel")):
        raise FormatError("bootstrap release metadata is missing or incompatible")
    channel = version["ReleaseChannel"]
    cross = sorted(set(cross))
    if target.name in cross:
        raise FormatError("CrossTarget must name a target other than the release host")

    def verified_file(relative):
        path = bootstrap / relative
        if not path.is_file() or hashes["sha256"].get(relative) != file_hash(path):
            raise FormatError(f"bootstrap artifact failed integrity verification: {relative}")
        return path

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        staged = Path(temp) / "Robix"
        support = TargetSupport.catalog(target, minimal, cross)
        target_folders = [name for name, row in support["Targets"].items() if row["Availability"] != "Omitted"]
        for directory in (*DIRECTORIES, *(f"Packages/{name}" for name in Layout.PACKAGE_DIRECTORIES), "Shared/Toolchain", "Shared/LLVM",
                          *(f"Shared/{name}" for name in target_folders), f"Library/{target.name}"):
            (staged / directory).mkdir(parents=True, exist_ok=True)
        for name in Layout.BINARIES + Layout.HELPERS:
            binary = Layout.release_binary(name, target)
            directory = staged / "Bin" if name in Layout.BINARIES else staged / "Library" / target.name
            shutil.copy2(verified_file(binary), directory / binary)
        for name in Layout.RUNTIME_IR:
            shutil.copyfile(verified_file(name), staged / "Shared" / target.name / name)
        library = staged / Layout.library_inventory(target)["TargetRuntime"]
        subprocess.run(["llvm-ar", "--format=gnu", "rcsD", library, verified_file("Host.o")], check=True)
        packages, files = Packages.builtin_snapshot(builtin)
        if {f"Packages/{relative.as_posix()}" for relative in files} != {
                name for name in hashes["sha256"] if name.startswith("Packages/")}:
            raise FormatError("bootstrap standard package inventory is stale")
        rewritten = {}
        omitted = set()
        for relative in files:
            if relative.suffix != ".rxp":
                continue
            payload, excluded = Packages.release_manifest(builtin / relative, {target.name, *cross})
            if excluded:
                rewritten[relative] = payload
                omitted.update(relative.parent / name for name in excluded)
        for relative in files:
            snapshot = verified_file((Path("Packages") / relative).as_posix())
            if file_hash(snapshot) != file_hash(builtin / relative):
                raise FormatError(f"bootstrap standard package file is stale: {relative}")
            if relative in omitted:
                continue
            destination = staged / "Packages/Builtin" / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            if relative in rewritten:
                destination.write_bytes(rewritten[relative])
            else:
                shutil.copyfile(snapshot, destination)
        if any((staged / "Packages/Installed").iterdir()):
            raise FormatError("fresh distributions must have an empty Packages/Installed")
        toolchain = staged / "Shared/Toolchain"
        for name in Layout.MANAGED_MODULES:
            if name == Release.DESCRIPTOR.name:
                (toolchain / name).write_bytes(Release.descriptor(version).encode("utf-8"))
            else:
                shutil.copyfile(scripts / name, toolchain / name)
        for name in Layout.BENCHMARK_ASSETS:
            benchmark = toolchain / "Benchmarks" / name
            benchmark.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(scripts.parent / "Benchmarks" / name, benchmark)
        notices = scripts.parent / "Distribution/Notices"
        provenance = json.loads((notices / "Provenance.json").read_text(encoding="utf-8"))
        license_file = notices / "LLVM.txt"
        if file_hash(license_file) != provenance["LLVM.txt"]["Sha256"]:
            raise FormatError("LLVM notice does not match its provenance record")
        shutil.copyfile(license_file, staged / TargetSupport.LLVM_LICENSE)
        (staged / Layout.STARTUP).write_bytes(Layout.startup_info(target, llvm, channel).encode("utf-8"))
        for name in target_folders:
            path = staged / "Shared" / name / TargetSupport.IDENTITY
            path.write_bytes(TargetSupport.identity(Targets.TARGETS[name]).encode("ascii"))
            if name in cross:
                path.with_name("Toolchain.rxp").write_bytes(TargetSupport.cross_reference(
                    target, Targets.TARGETS[name], llvm).encode("utf-8"))
        has_native_profile = "nativeToolchain" in hashes
        for relative, content in ((TargetSupport.CATALOG, support),
                                  (TargetSupport.LLVM, TargetSupport.llvm_dependencies(
                                      target, llvm, native_profile=has_native_profile))):
            (staged / relative).write_text(json.dumps(content, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        documents = Layout.RELEASE_DOCUMENTS if include_documentation else ()
        guides = scripts.parent / "Documentation/Guides"
        for name in documents:
            source = guides / name
            if source.resolve() != source or not source.is_file():
                raise FormatError(f"missing release guide: {name}")
            shutil.copyfile(source, staged / "Documentation" / name)
        manifest = {**version_info(target, llvm, channel, native_profile=has_native_profile,
                                   registry_version=Targets.REGISTRY_VERSION),
                    "BuildProvenance": {"Source": hashes["source"], "CompilerGeneration": "Stage0",
                                        "BootstrapCompiler": hashes["stage0Compiler"]},
                    "MinimalTargetSupport": minimal,
                    "CrossTargets": cross,
                    "NativeDependencies": dependency_inventory(staged, target),
                    "BuiltinPackages": {package["Name"]: package["Version"] for package in packages if "Version" in package},
                    "Sha256": immutable_files(staged)}
        if documents:
            manifest["DocumentationFiles"] = list(documents)
        if has_native_profile:
            manifest["NativeToolchain"] = hashes["nativeToolchain"]
        if "buildPlatform" in hashes:
            manifest["BuildPlatform"] = hashes["buildPlatform"]
        (staged / Layout.MANIFEST).write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        verify(staged)
        smoke(staged, target, manifest)
        if output.exists() or output.is_symlink():
            raise FormatError(f"distribution destination already exists: {output}")
        staged.rename(output)
    return manifest
