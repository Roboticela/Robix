"""Check the Edition 1 keyword registry, lexing, diagnostics, and contextual names."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    work.mkdir()
    source = work / "Keywords.rx"

    def run(*args, status=0, payload=None):
        result = subprocess.run(args, input=payload, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    rows = list(map(json.loads, run(*cli, "keywords").stdout.splitlines()))
    registry = {row["Word"]: (row["Category"], row["Status"]) for row in rows}
    assert len(registry) == len(rows)
    active = "Package Import Class Struct Interface Function Constructor Destructor Var Const If Else While Break Continue Return True False Null Unsafe Async Await".split()
    contextual = "Partial".split()
    for words, expected in ((active, ("Reserved", "Active")),
                            (contextual, ("Contextual", "Staged")),
                            ("Syntax As Version Edition Source Type MutRef Is This Base Protected Internal "
                             "Get Set Where Operator Variadic".split(), ("Contextual", "GrammarPosition"))):
        assert all(registry[word] == expected for word in words)
    source.write_text(" ".join(registry), encoding="ascii")
    tokens = list(map(json.loads, run(*cli, "tokens", source).stdout.splitlines()))
    observed = {token["Text"]: token["Kind"] for token in tokens if token["Kind"] in {"Identifier", "ReservedKeyword"}}
    assert observed == {word: "ReservedKeyword" if category == "Reserved" else "Identifier"
                        for word, (category, _) in registry.items()}

    compiler, interpreter, self_host = (build / (name + EXT) for name in ("Robixc", "Robix", "SelfHost"))
    source.write_text("function Main(): Int32 { Var if = 42; return if; }", encoding="ascii")
    for tool in (compiler, interpreter):
        result = run(tool, source, "--Verify", "--Json")
        warned = [entry for entry in map(json.loads, result.stderr.splitlines()) if entry["Code"] == "03.01"]
        assert [(entry["Actual"], entry["Expected"]) for entry in warned] == [("function", "Function"), ("return", "Return")]
        assert all(entry["Expected"] in entry["Suggestion"] for entry in warned)
    run(interpreter, source, status=42)
    source.write_text("Type Alias = Int32;", encoding="ascii")
    run(compiler, source, "--Verify")
    source.write_text("Function Base(): Int32 { Return 1; } "
                      "Function Main(): Int32 { Mut Var base = 0; Mut Var else = 0; "
                      "base = 40; else = 1; Return base + else + Base(); }", encoding="ascii")
    run(interpreter, source, status=42)

    for word in ("Async", "Await"):
        source.write_text(f"Function Main(): Int32 {{ Var {word} = 0; Return 0; }}", encoding="ascii")
        assert b"Name002" in run(compiler, source, "--Verify", status=1).stderr
        assert b"reserved keyword" in run(self_host, status=1, payload=source.read_bytes()).stderr
    for body in ("If (True) {} Else {} Return 0;", "While (True) { Break; } Return 0;",
                 "While (True) { Continue; } Return 0;"):
        source.write_text(f"Function Main(): Int32 {{ {body} }}", encoding="ascii")
        run(compiler, source, "--Verify")


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.05 keyword registry, casing diagnostics and compatibility passed")
