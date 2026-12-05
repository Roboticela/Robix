"""Plan and run selected development conformance suites."""
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

import Layout
import Phase2
import Specification
from Formats import FormatError
from Tools.CheckArtifacts import verify as verify_artifacts


INSPECTION_TOOLS = ("llvm-dis", "llvm-dwarfdump", "llvm-nm")


GROUPS = {
    "Bootstrap": ("SeedSmoke", "ComponentInventory"),
    "Lexer": ("EncodingWorkflow", "LexicalWorkflow", "CommentWorkflow", "NumericWorkflow", "LiteralWorkflow"),
    "Parser": ("CompilationUnits", "Blocks", "Expressions"),
    "Semantics": ("Bindings", "Operators", "NegativeFixtures"),
    "Types": ("TypeGrammar", "Generics", "Nullability"),
    "Ownership": ("OwnershipTransfers", "Lifecycle"),
    "MemoryLeaks": ("Lifecycle", "OwnershipTransfers"),
    "MemoryGrowth": ("MemoryGrowth", "StackFrames", "NativeAllocator"),
    "SyntaxExtensions": ("SyntaxRegistry", "PackageArchitecture"),
    "Interpreter": ("InterpreterVerification", "InteractiveSyntax"),
    "NativeCompiler": ("NativeCompiler", "ArtifactFormats", "LinkerIntegration", "HostedStartup", "HostedTermination"),
    "Differential": ("RepositoryLayout", "InterpreterVerification"),
    "BootstrapStages": ("BootstrapGenerations",),
    "Packages": ("PackageArchitecture", "BuiltinLayout", "PackageCatalog", "InstalledStorage"),
    "Projects": ("ProjectManagement", "ProjectTemplates", "TestingWorkflow"),
    "CommandLine": ("InteractiveSyntax", "ProjectTemplates"),
    "Diagnostics": ("Diagnostics",),
    "NativeInterop": ("NativeAccess", "ForeignInterface", "AtomicOperations", "NativeCompiler", "NativeSymbols", "NativeLibraries",
                      "TargetDataLayout", "CDataModel", "InternalAbi",
                      "VirtualDispatch", "BinaryPackages", "WindowsCallingConvention", "SystemVCallingConvention",
                      "WindowsARM64CallingConvention", "LinuxARM64CallingConvention"),
    "Assembly": ("PlatformWorkflow", "FreestandingStartup", "ExecutableSections", "AssemblyIntegration", "AssemblyExecution", "NativeAccess"),
    "Targets": ("TargetRegistry", "LLVMTargets", "ProcessorArchitecture", "ProcessorFeatures", "PlatformWorkflow",
                "ArtifactFormats", "PortablePaths"),
    "MalformedInput": ("TrustWorkflow", "NegativeFixtures"),
}


def test_path(root, name):
    directory = "Bootstrap/Tests" if name in {"SeedSmoke", "ComponentInventory"} else "Tests"
    return root / directory / f"{name}.py"


def verify_layout(root):
    suites = set(suite for group in GROUPS.values() for suite in group)
    for suite in sorted(suites):
        if not test_path(root, suite).is_file():
            raise FormatError(f"missing conformance suite: {suite}")
    for fixture in (root / "Tests/Fixtures/Invalid").iterdir():
        if not fixture.is_file() or not fixture.name.endswith(".rx.txt"):
            raise FormatError(f"expected invalid source in a non-compilable .rx.txt fixture: {fixture}")
    for path in (root / "Packages/Builtin").rglob("*.test.rx"):
        if not (path.parent / f"{path.parent.name}.rxp").is_file():
            raise FormatError(f"built-in test must stay with its package manifest: {path}")
    return {"Groups": len(GROUPS), "Suites": len(suites)}


def run(root, build, groups):
    layout = verify_layout(root)
    artifacts = verify_artifacts(build)
    Specification.check(root)
    required_tools = (*Layout.LLVM_TOOLS, *INSPECTION_TOOLS)
    if sys.platform == "win32":
        required_tools += ("lld-link",)
    missing = [tool for tool in required_tools if shutil.which(tool) is None]
    if missing:
        raise FormatError("missing conformance prerequisites: " + ", ".join(missing))
    selections = groups or GROUPS
    suites = list(dict.fromkeys(suite for group in selections for suite in GROUPS[group]))
    with TemporaryDirectory(prefix="RobixConformance-") as folder:
        work = Path(folder)
        for name in suites:
            arguments = (build, work / name)
            if name in Phase2.NATIVE_DRIVER_SUITES:
                arguments = (Layout.tool(build, "Robixc"), Layout.tool(build, "Robix"), work / name)
            elif name == "SeedSmoke":
                arguments = (Layout.tool(build, "Seed"),)
            elif name == "ComponentInventory":
                arguments = ()
            elif name == "InstalledStorage":
                arguments = (work / name,)
            print(f"Running {name}", file=sys.stderr, flush=True)
            subprocess.run([sys.executable, "-B", test_path(root, name), *arguments],
                           cwd=root, check=True, stdout=sys.stderr)
    return {"Layout": layout, "Prerequisites": artifacts, "Selected": list(selections), "Executed": suites}
