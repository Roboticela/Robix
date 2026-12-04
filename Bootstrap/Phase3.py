"""Verify Phase 3 architecture and acceptance in checklist order."""
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

import Components
import Benchmark
import Conformance
import Distribution
from Formats import FormatError
import Layout
import Packages
import Repository
import ToolchainSource
from Tools.CheckArtifacts import verify as verify_artifacts


ARCHITECTURE = (
    ("IndependentSeed",),
    ("SourceLayout",),
    ("SourceLayout", "RepositoryLayout"),
    ("BuiltinLayout",),
    ("BuiltinLayout",),
    ("InstalledStorage",),
    ("ArtifactFormats",),
    ("BuildLayout",),
    ("ArtifactFormats",),
    ("BuildLayout",),
    ("BuildLayout",),
    ("ReleaseLayout",),
    ("ReleaseLayout",),
    ("ReleaseLayout",),
    ("DistributionWorkflow",),
    ("DistributionWorkflow",),
    ("SourceLayout", "Formats"),
    ("DependencyStorage",),
    ("Formats",),
    ("ReservedFormats",),
    ("FixedPoint", "BootstrapGenerations"),
    ("Ownership",),
)

ACCEPTANCE = (
    ("RepositoryPolicy",),
    ("IndependentSeed", "ComponentInventory"),
    ("SourceLayout",),
    ("RepositoryLayout",),
    ("SharedVerification",),
    ("NativeBindings",),
    ("FixedPoint", "BootstrapGenerations"),
    ("BuiltinLayout",),
    ("InstalledStorage",),
    ("ArtifactFormats",),
    ("BuildLayout",),
    ("BuildLayout",),
    ("ReleaseLayout",),
    ("ProjectTemplates",),
    ("Documentation",),
    ("PortablePaths",),
    ("GitPolicy",),
    ("DistributionWorkflow", "InstallationLifecycle"),
    ("Constitution",),
    ("Edition1Specification",),
    ("Formats", "ReservedFormats"),
    ("DependencyStorage",),
    ("FixedPoint", "SourceLayout"),
    ("DecisionRecord",),
    ("Phase4Handoff",),
)


def independent_seed(root, directory, cmake):
    command = [cmake, "-S", root / "Bootstrap", "-B", directory,
               "-DBUILD_TESTING=ON", "-DCMAKE_BUILD_TYPE=Release", f"-DPython3_EXECUTABLE={sys.executable}"]
    subprocess.run(command, check=True, stdout=sys.stderr)
    subprocess.run([cmake, "--build", directory, "--config", "Release"], check=True, stdout=sys.stderr)
    executable = Path(shutil.which(cmake) or cmake)
    ctest = executable.with_name("ctest" + executable.suffix)
    subprocess.run([ctest, "-C", "Release", "--test-dir", directory, "--no-tests=error",
                    "--output-on-failure"], check=True, stdout=sys.stderr)


def verify(root, build, release, *, cmake="cmake", architecture_only=False, c_flags=()):
    import Foundation
    import Phase2
    import Specification

    results = {}
    reports = {}
    with TemporaryDirectory(prefix="RobixPhase3-") as temporary:
        work = Path(temporary)

        def suite(name, *args):
            subprocess.run([sys.executable, "-B", root / "Tests" / f"{name}.py", *args],
                           cwd=root, check=True, stdout=sys.stderr)

        def release_layout():
            Distribution.verify(release)
            for path in ("Packages/Installed", "Documentation"):
                if any((release / path).iterdir()):
                    raise FormatError(f"staged release requires an empty {path}")

        def ownership():
            Repository.check_root_ownership(root, Repository.managed_paths(root))
            Components.check_package_ownership(root, Packages.catalog(root / "Packages/Builtin"))
            document = (root / "Specifications/Architecture/BuiltinPackages.md").read_text(encoding="utf-8")
            if "../../Packages/Builtin/Catalog.json" not in document or "../../Bootstrap/PackageComponents.json" not in document:
                raise FormatError("built-in package architecture must reference its catalog and component ownership")

        def documentation():
            for name in ("Repository", "BuildLayout", "RobixToolchain", "Interpreter", "NativeBindings",
                         "BuiltinPackages", "Installation", "ProjectTemplates"):
                if not (root / "Specifications/Architecture" / f"{name}.md").is_file():
                    raise FormatError(f"missing development architecture specification: {name}")
            Specification.check(root)
            index = Phase2.checked_document(root / "Documentation/README.md")
            for location in ("Language", "Packages", "Commands", "Assembly", "Bedrock"):
                if f"Guides/{location}" not in index:
                    raise FormatError(f"missing documentation reservation: {location}")
            for name in Layout.RELEASE_DOCUMENTS:
                if f"(Guides/{name})" not in index:
                    raise FormatError(f"missing approved release guide: {name}")
            release_layout()

        def constitution():
            reports["Phase1"] = Foundation.check(root, allow_missing_phase2_plan=True)
            reports["Phase2PlanPresent"] = (root / "Phases/2.md").is_file()

        def edition1_specification():
            for criterion in ("52.19", "52.22", "52.24"):
                Phase2.verify(root, build, criterion, c_flags=c_flags)
            reports["Phase2Criteria"] = ["52.19", "52.22", "52.24"]

        record = root / "Documentation/Phase3Acceptance.md"

        def decisions():
            content = Phase2.checked_document(record)
            rows = [line.split("|")[1].strip() for line in content.splitlines() if line.startswith("| 37.")]
            if rows != [f"37.{number:02}" for number in range(1, len(ACCEPTANCE) + 1)]:
                raise FormatError("record Phase 3 acceptance evidence in checklist order")
            if "## Directory decisions and open work" not in content:
                raise FormatError("record the outstanding architecture decisions")

        def handoff():
            Conformance.verify_layout(root)
            Benchmark.verify_layout(root)
            plan = (root / "Phases/3.md").read_text(encoding="utf-8")
            pending = [line.split()[0] for line in plan.splitlines() if
                       len(line) > 6 and line[:2].isdigit() and line[2] == "." and
                       line[3:5].isdigit() and line[5] == " " and not line.startswith("37.")]
            if ("## Phase 4 handoff" not in record.read_text(encoding="utf-8") or
                    "../Documentation/Phase3Acceptance.md" not in plan):
                raise FormatError("link the Phase 4 handoff from the Phase 3 checklist")
            if pending and "**Phase 3 — Incomplete**" not in plan:
                raise FormatError("keep Phase 3 open while earlier checklist criteria remain")
            reports["EarlierPending"] = pending

        checks = {
            "IndependentSeed": lambda: independent_seed(root, work / "Seed", cmake),
            "SourceLayout": lambda: ToolchainSource.check_layout(root),
            "InstalledStorage": lambda: suite("InstalledStorage", work / "InstalledStorage"),
            "ReleaseLayout": release_layout,
            "Formats": lambda: suite("Formats", build),
            "DependencyStorage": lambda: Phase2.verify_dependency_storage(work),
            "ReservedFormats": lambda: (ToolchainSource.check_source_formats(root),
                                         Phase2.verify_reserved_formats(build, work)),
            "FixedPoint": lambda: verify_artifacts(build),
            "Ownership": ownership,
            "RepositoryPolicy": lambda: Repository.check_repository(root),
            "ComponentInventory": lambda: Components.check(root),
            "SharedVerification": lambda: (Components.check_shared_dependencies(root),
                                           suite("InterpreterVerification", build, work / "InterpreterVerification")),
            "NativeBindings": lambda: suite("NativeCompiler", build, work / "NativeCompiler"),
            "Documentation": documentation,
            "GitPolicy": lambda: (Repository.source_control(root), Repository.check_staged(root)),
            "InstallationLifecycle": lambda: suite("InstallationLifecycle", release),
            "Constitution": constitution,
            "Edition1Specification": edition1_specification,
            "DecisionRecord": decisions,
            "Phase4Handoff": handoff,
        }
        verified = set()
        sections = [(36, ARCHITECTURE)]
        if not architecture_only:
            sections.append((37, ACCEPTANCE))
        for section, criteria in sections:
            for number, evidence in enumerate(criteria, 1):
                criterion = f"{section}.{number:02}"
                for name in evidence:
                    if name not in verified:
                        print(f"{criterion} {name}", file=sys.stderr, flush=True)
                        if name in checks:
                            checks[name]()
                        else:
                            suite(name, build, work / name)
                        verified.add(name)
                results[criterion] = evidence
    return {"Phase": 3, "Checks": results, **reports}
