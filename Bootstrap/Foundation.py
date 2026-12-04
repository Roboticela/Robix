"""Check the Phase 1 constitution, acceptance record and Phase 2 handoff."""
import re

from Formats import FormatError, source_role

SECTION_TOTALS = (12, 14, 18, 16, 18, 18, 19, 17, 22, 21, 23, 18, 15, 19, 17, 19, 22, 18, 19, 21, 27, 14, 13, 19, 20)


def check(root, *, allow_missing_phase2_plan=False):
    phase = root / "Phases/1.md"
    completed = root / "Phases/Completed.md"
    record = root / "Documentation/Phase1Acceptance.md"
    phase2_plan = root / "Phases/2.md"
    check_phase2_plan = phase2_plan.is_file() or not allow_missing_phase2_plan
    constitution = phase.read_text(encoding="utf-8") if phase.is_file() else ""
    entries = completed.read_text(encoding="utf-8").partition("\n## Phase 2\n")[0]
    acceptance = record.read_text(encoding="utf-8")

    sections = [(int(section), int(done), int(total)) for section, done, total in re.findall(
        r"(?m)^## \*\*1\.(\d\d) [^\n]+\n\n(\d+) of (\d+) completed$", constitution)]
    if constitution and sections != [(section, total, total) for section, total in enumerate(SECTION_TOTALS, 1)]:
        raise FormatError("Phase 1 requires 25 fully completed sections")
    expected = [f"{section:02}.{item:02}" for section, total in enumerate(SECTION_TOTALS, 1)
                for item in range(1, total + 1)]
    actual = re.findall(r"(?m)^(\d\d\.\d\d) \S", entries)
    if len(expected) != 459 or actual != expected or re.search(r"(?m)^\d\d\.\d\d ", constitution):
        raise FormatError("Phase 1 completed requirements must appear exactly once and in checklist order")
    if constitution and (re.findall(r"(?m)^# \*\*(\d+)\*\*$", constitution) != ["459", "459", "0"] or not all(
            marker in constitution for marker in ("**100%**", "**Phase 1 — Complete**", "0 requirements remaining"))):
        raise FormatError("Phase 1 summary does not match the completed requirements")

    decisions, criteria = acceptance.split("## Acceptance criteria in checklist order", 1)
    recorded = re.findall(r"(?m)^\| ([^|]+?) \| (Accepted|Deferred) \| ([^|]+?) \|$", decisions)
    if len(recorded) != 19 or len({decision for decision, _, _ in recorded}) != 19 or any(
            status == "Deferred" and "Phase 2" not in reason for _, status, reason in recorded):
        raise FormatError("record all 19 foundational decisions and the phase for each deferral")
    evidence = re.findall(r"(?m)^\| (25\.\d\d) \| (.+) \|$", criteria)
    if [item for item, _ in evidence] != expected[-20:] or any(".py)" not in text for _, text in evidence[1:-1]):
        raise FormatError("record all 20 acceptance criteria in order with their verification evidence")
    for target in re.findall(r"\]\(([^)]+)\)", acceptance):
        reference = (record.parent / target).resolve()
        if not check_phase2_plan and reference == phase2_plan:
            continue
        if not reference.is_file():
            raise FormatError(f"missing Phase 1 acceptance reference {target}")
    if check_phase2_plan and "../Documentation/Phase1Acceptance.md" not in phase2_plan.read_text(encoding="utf-8"):
        raise FormatError("Phase 2 must link to the accepted Phase 1 foundation")
    for suffix in ("rxu", "rx3d"):
        try:
            source_role(root / f"Reserved.{suffix}")
        except FormatError as error:
            if "reserved" in str(error):
                continue
        raise FormatError(f".{suffix} must remain reserved")
    return {"Phase": 1, "Completed": len(actual), "Remaining": 0, "Decisions": len(recorded),
            "DeferredToPhase2": [decision for decision, status, _ in recorded if status == "Deferred"],
            "AcceptanceCriteria": len(evidence)}
