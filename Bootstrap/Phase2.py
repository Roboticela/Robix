"""Run and validate the Phase 2 specification acceptance checks."""
from collections import Counter
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from Formats import FormatError, Parser, load, source_role
import Foundation
import Specification


# Paths are relative to the repository. Suites run in isolated fixture directories.
CRITERIA = {
    "52.01": (("LexicalGrammar.ebnf", "SourceEncoding.md", "LexicalTokens.md", "NumericLiterals.md", "StringLiterals.md"),
              ("EncodingWorkflow", "LexicalWorkflow", "CommentWorkflow", "NumericWorkflow", "LiteralWorkflow")),
    "52.02": (("KernelGrammar.ebnf", "CompilationUnits.md", "Blocks.md"),
              ("CompilationUnits", "TypeGrammar", "Blocks")),
    "52.03": (("KernelKeywords.md", "Modifiers.md"),
              ("KeywordWorkflow", "Modifiers")),
    "52.04": (("PackageGrammar.ebnf", "SyntaxRegistry.md", "PackageImports.md"),
              ("SyntaxRegistry", "PackageImports")),
    "52.05": (("Operators.md", "Arithmetic.md"),
              ("Operators", "EqualityConversions")),
    "52.06": (("Bindings.md", "Expressions.md", "Functions.md", "Callables.md"),
              ("Bindings", "Expressions", "FunctionCalls", "Callables")),
    "52.07": (("Types.md", "Primitives.md", "Generics.md", "Nullability.md"),
              ("TypeGrammar", "Primitives", "Generics", "Nullability")),
    "52.08": (("Classes.md", "Structs.md", "Interfaces.md", "Properties.md", "ControlFlow.md"),
              ("Classes", "Structs", "Interfaces", "Properties", "ControlFlow")),
    "52.09": (("Ownership.md", "Lifecycle.md"),
              ("OwnershipTransfers",)),
    "52.10": (("Ownership.md", "Lifecycle.md", "MemoryGrowth.md"),
              ("Lifecycle", "OwnershipTransfers", "MemoryGrowth")),
    "52.11": (("Ownership.md", "Verification.md", "NativeAccess.md"),
              ("OwnershipTransfers", "Nullability", "NativeAccess", "Diagnostics")),
    "52.12": (("MemoryGrowth.md",),
              ("MemoryGrowth",)),
    "52.13": (("NativeAccess.md",),
              ("NativeAccess",)),
    "52.14": (("Errors.md", "Lifecycle.md"),
              ("Lifecycle", "Diagnostics")),
    "52.15": (("ControlFlow.md", "Verification.md"),
              ("SyntaxRegistry",)),
    "52.16": (("SyntaxRegistry.md", "PackageGrammar.ebnf"),
              ("SyntaxRegistry", "PackageArchitecture")),
    "52.17": (("ExecutionUnits.md",),
              ("ExitCodes",)),
    "52.18": (("ExecutionUnits.md", "KernelGrammar.ebnf"),
              ("TestingWorkflow",)),
    "52.19": (("ExecutionUnits.md", "KernelGrammar.ebnf"), ()),
    "52.20": (("Interactive.md", "KernelGrammar.ebnf"), ("InteractiveSyntax",)),
    "52.21": (("Verification.md",), ("Diagnostics",)),
    "52.22": (("Ambiguities.md", "Verification.md"), ()),
    "52.23": (("Primitives.md", "SyntaxRegistry.md", "StringLiterals.md"), ()),
    "52.24": (("Ownership.md", "ExecutionUnits.md"), ()),
    "52.25": (("ExecutionUnits.md",), ()),
    "52.26": (("CompilationUnits.md",), ()),
    "52.27": (("README.md", "Verification.md"), ()),
    "52.28": (("README.md",), ()),
}
NATIVE_DRIVER_SUITES = {"Diagnostics", "ExitCodes", "PackageArchitecture"}


def native_tool(build, name):
    tool = build / (name + (".exe" if os.name == "nt" else ""))
    if not tool.is_file():
        raise FormatError(f"missing {tool}: build the bootstrap before running acceptance checks")
    return tool


def run_tool(*command, status=0):
    result = subprocess.run(command, capture_output=True, text=True, timeout=45)
    if result.returncode != status:
        raise FormatError(f"{command[0]} returned {result.returncode}, expected {status}: {result.stderr}")
    return result


def verify_runtime(root, build, work):
    compiler = native_tool(build, "Robixc")
    ownership = root / "Examples/Ownership.rx"
    hosted, freestanding = work / "Hosted.ll", work / "Freestanding.ll"
    run_tool(compiler, ownership, hosted, "--Emit", "IR")
    run_tool(compiler, root / "Examples/Bedrock/Boot.rx", freestanding, "--Emit", "IR", "--Freestanding")
    hosted_ir = hosted.read_text(encoding="utf-8")
    freestanding_ir = freestanding.read_text(encoding="utf-8")
    if "call ptr @malloc(" not in hosted_ir or "call void @free(" not in hosted_ir:
        raise FormatError("52.24: the owned-cell example must allocate and release its storage explicitly")
    if re.search(r"@(?:GC_|BoehmGC)", hosted_ir + freestanding_ir, re.IGNORECASE):
        raise FormatError("52.24: an acceptance example depends on a garbage collector")
    if "Robix.Boot" not in freestanding_ir or re.search(r"@(?:malloc|calloc|realloc|free)\b", freestanding_ir):
        raise FormatError("52.24: freestanding startup must work without a hosted allocator")
    executable = work / ("Ownership.exe" if os.name == "nt" else "Ownership")
    run_tool(compiler, ownership, executable)
    run_tool(executable)


def checked_document(path):
    if not path.is_file():
        raise FormatError(f"missing acceptance evidence {path}")
    content = path.read_text(encoding="utf-8")
    for target in re.findall(r"\]\(([^)]+)\)", content):
        if not (path.parent / target.split("#", 1)[0]).is_file():
            raise FormatError(f"{path.name}: missing acceptance reference {target}")
    return content


def verify_ambiguities(root):
    content = checked_document(root / "Documentation/Specification/Ambiguities.md")
    entries = re.findall(r"(?m)^\| (50\.\d\d) \| [^|\n]+ \| [^|\n]+ \|$", content)
    if entries != [f"50.{index:02}" for index in range(1, 22)] or "## Deferred and excluded grammar" not in content:
        raise FormatError("52.22: the grammar record must cover all 21 ambiguity dispositions in order")
    return len(entries)


def check_foundation(root):
    foundation = Foundation.check(root)
    directory = root / "Documentation"
    original = (directory / "Phase1Acceptance.md").read_text(encoding="utf-8")
    decisions = original.partition("## Acceptance criteria in checklist order")[0]
    expected = re.findall(r"(?m)^\| ([^|]+?) \| (?:Accepted|Deferred) \| ", decisions)
    acceptance = checked_document(directory / "Phase2Acceptance.md")
    crosswalk = acceptance.partition("## Phase 1 decisions\n")[2].split("\n## ", 1)[0]
    actual = re.findall(r"(?m)^\| ([^|]+?) \| [^|\n]+ \| \[[^]]+\]\([^)]+\) \|$", crosswalk)
    if actual != expected or len(actual) != foundation["Decisions"]:
        raise FormatError("52.23: reconcile every Phase 1 decision in its original order")
    return len(actual)


def check_decisions(root):
    acceptance = checked_document(root / "Documentation/Phase2Acceptance.md")
    record = acceptance.partition("## Approved architectural decisions\n")[2].split("\n## ", 1)[0]
    labels = re.findall(r"(?m)^\| ([^|]+?) \| [^|\n]+ \| \[[^]]+\]\([^)]+\) \|$", record)
    if len(labels) != 9 or len(set(labels)) != len(labels):
        raise FormatError("52.27: record all nine architectural decisions with reasons and evidence")
    return len(labels)


def verify_manifest_grammar(work):
    path = work / "Acceptance.rxp"
    cases = (
        ('Project Acceptance { Entry = "Main.rx"; }', "Project"),
        ('Package Acceptance { Version = "1.0.0"; Entry = "Package.rx"; }', "Package"),
        ('Workspace Acceptance { Member = "App.rxp"; Member = "Tests.rxp"; }', "Workspace"),
        ('Toolchain Acceptance { LanguageEdition = "1"; }', "Toolchain"),
        ('Project Acceptance { Entry = "Main.rx" }', None),
        ('Workspace Acceptance { Entry = "Main.rx"; }', None),
        ('Project Acceptance { Entry = "Main.rx"; Entry = "Other.rx"; }', None),
    )
    for source, expected in cases:
        try:
            role = Parser(path, source.encode("utf-8")).manifest()["Kind"]
        except FormatError:
            role = None
        if role != expected:
            raise FormatError(f"52.19: expected manifest role {expected} from {source}")


def verify_dependency_storage(work):
    directory = work / "DependencyStorage"
    directory.mkdir()
    manifest = directory / "Acceptance.rxp"
    integrity = "sha256:" + "ab" * 32
    manifest.write_text(
        'Project Acceptance { Dependency Local { Requested = "^1"; Resolved = "1.0.0"; '
        f'Integrity = "{integrity}"; }} }}', encoding="utf-8")
    expected = {"Requested": "^1", "Resolved": "1.0.0", "Integrity": integrity}
    if load(manifest)["Dependency"]["Local"] != expected:
        raise FormatError("52.25: dependency requests, pins and integrity must be read from .rxp")
    for name in ("Robix.lock", "Acceptance.rxlock", "Dependencies.json", "Dependencies.toml", "package-lock.json"):
        sidecar = directory / name
        sidecar.touch()
        try:
            load(manifest)
        except FormatError as error:
            if "store Robix dependency and lock records inside the project .rxp" not in str(error):
                raise
        else:
            raise FormatError(f"52.25: accepted a separate dependency or lock file {name}")
        finally:
            sidecar.unlink()


def verify_reserved_formats(build, work):
    tools = [native_tool(build, name) for name in ("Robixc", "Robix")]
    for suffix in (".rxu", ".rx3d"):
        source = work / ("Reserved" + suffix)
        source.write_text("Function Main(): Int32 { Return 0; }\n", encoding="utf-8")
        try:
            source_role(source)
        except FormatError as error:
            if "reserved for future development" not in str(error):
                raise
        else:
            raise FormatError(f"52.26: .rxp tooling accepted reserved source {suffix}")
        for tool in tools:
            result = run_tool(tool, source, "--Verify", status=1)
            if "Unit004" not in result.stderr or "reserved for future development" not in result.stderr:
                raise FormatError(f"52.26: {tool.name} must diagnose reserved source {suffix}")


def run_suite(root, build, work, suite):
    if suite in NATIVE_DRIVER_SUITES:
        arguments = [native_tool(build, "Robixc"), native_tool(build, "Robix"), work]
    else:
        arguments = [build, work]
    command = [sys.executable, "-B", root / "Tests" / f"{suite}.py", *arguments]
    if subprocess.run(command, cwd=root).returncode:
        raise FormatError(f"Phase 2 evidence suite failed: {suite}")


def check_record(root, *, allow_last=False):
    checklist = root / "Phases/2.md"
    completion = root / "Phases/Completed.md"
    acceptance = root / "Documentation/Phase2Acceptance.md"
    plan = checklist.read_text(encoding="utf-8")
    ledger = completion.read_text(encoding="utf-8").partition("\n## Phase 2\n")[2].split("\n## Phase ", 1)[0]
    sections = [(int(section), int(done), int(total)) for section, done, total in re.findall(
        r"(?m)^## \*\*2\.(\d\d) [^\n]+\n\n(\d+) of (\d+) completed$", plan)]
    if [section for section, _, _ in sections] != list(range(1, 53)):
        raise FormatError("Phase 2 requires all 52 checklist sections")
    expected = [f"{section:02}.{item:02}" for section, _, total in sections for item in range(1, total + 1)]
    final_ids = expected[-28:]
    if list(CRITERIA) != final_ids or len(expected) != 1147:
        raise FormatError("Phase 2 acceptance criteria do not match the Edition 1 checklist")

    item_pattern = r"(?m)^(\d\d\.\d\d) \S"
    pending = re.findall(item_pattern, plan)
    completed = re.findall(item_pattern, ledger)
    if pending and (not allow_last or pending != ["52.28"]):
        raise FormatError(f"Phase 2 has incomplete criteria: {', '.join(pending)}")
    if Counter(completed + pending) != Counter(expected):
        raise FormatError("every Phase 2 requirement must appear exactly once")
    if [item for item in completed if item.startswith("52.")] != final_ids[:28 - len(pending)]:
        raise FormatError("Phase 2 acceptance criteria must be completed in checklist order")
    by_section = Counter(int(item[:2]) for item in completed)
    if any(by_section[section] != done for section, done, _ in sections):
        raise FormatError("Phase 2 section counts disagree with the completed requirements")
    totals = re.findall(r"(?m)^# \*\*(\d+)\*\*$", plan)
    if totals != [str(len(expected)), str(len(completed)), str(len(pending))]:
        raise FormatError("Phase 2 master totals disagree with the completed requirements")
    if not pending and not all(marker in plan for marker in ("**100%**", "**Phase 2 — Complete**", "0 requirements remaining")):
        raise FormatError("Phase 2 summary must mark the completed phase")

    record = checked_document(acceptance)
    reference = "../Documentation/Phase2Acceptance.md"
    phase_three = (root / "Phases/3.md").read_text(encoding="utf-8")
    if reference not in plan or reference not in phase_three:
        raise FormatError("Phase 2 and its Phase 3 handoff must link to the acceptance record")
    evidence = re.findall(r"(?m)^\| (52\.\d\d) \| ([^|]+) \|$", record)
    if [item for item, _ in evidence] != final_ids or any("](" not in text for _, text in evidence):
        raise FormatError("record verification evidence for all 28 Phase 2 acceptance criteria in order")
    return {"Phase": 2, "Completed": len(completed), "Remaining": len(pending),
            "AcceptanceCriteria": len(evidence), "ArchitecturalDecisions": check_decisions(root),
            "Phase1Decisions": check_foundation(root), "NextPhase": 3}


def verify(root, build, selected=None, *, c_flags=()):
    if selected is not None and selected not in CRITERIA:
        raise FormatError(f"unknown Phase 2 acceptance criterion {selected}")
    specification = Specification.check(root)
    verified = []
    completed_suites = set()
    evidence = {}
    with TemporaryDirectory(prefix="RobixPhase2-") as temporary:
        work = Path(temporary)
        for item, (documents, suites) in CRITERIA.items():
            if selected is not None and item != selected:
                continue
            for document in documents:
                if not (root / "Documentation/Specification" / document).is_file():
                    raise FormatError(f"{item}: missing specification evidence {document}")
            for suite in suites:
                if suite not in completed_suites:
                    run_suite(root, build, work / suite, suite)
                    completed_suites.add(suite)
            if item == "52.19":
                verify_manifest_grammar(work)
            if item == "52.22":
                evidence["AmbiguityDecisions"] = verify_ambiguities(root)
                evidence["SharedFrontendExamples"] = Specification.check_frontend_overlap(
                    native_tool(build, "Seed"), native_tool(build, "SelfHost"),
                    work / "SharedFrontend", c_flags)
            if item == "52.23":
                evidence["Phase1Decisions"] = check_foundation(root)
            if item == "52.24":
                verify_runtime(root, build, work)
            if item == "52.25":
                verify_dependency_storage(work)
            if item == "52.26":
                verify_reserved_formats(build, work)
            if item == "52.27":
                evidence["ArchitecturalDecisions"] = check_decisions(root)
            if item == "52.28":
                evidence["Acceptance"] = check_record(root, allow_last=selected == "52.28")
            verified.append(item)
    return {"Phase": 2, "Verified": verified, "IntegrationSuites": len(completed_suites),
            "Specification": specification, **evidence}
