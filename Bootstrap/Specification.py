"""Validate the editioned grammar and its conformance examples."""
from functools import lru_cache
import json
from pathlib import Path
import re
import subprocess

from Formats import FormatError, IDENT, Parser, QUALIFIED, TOKEN as MANIFEST_TOKEN


RULE = re.compile(r"([LKCP][0-9]{3}) ([a-z][a-z0-9]*(?:-[a-z0-9]+)*) = (.+) ;")
TOKEN = re.compile(r'\s+|@?"(?:[^"\\]|\\.)*"|<[a-z-]+>|[a-z][a-z0-9-]*|[|,()\[\]{}]')
EXTERNAL = {
    "identifier-token": lambda value: bool(IDENT.fullmatch(value)),
    "qualified-token": lambda value: bool(QUALIFIED.fullmatch(value)),
    "package-segment-token": lambda value: bool(re.fullmatch(r"[A-Za-z][A-Za-z_0-9]*", value)),
    "string-token": lambda value: value.startswith('"') and isinstance(json.loads(value), str),
    **{name: lambda value, unit=name: value == f"<{unit}>" for name in
       ("source-unit", "test-directive", "statement-unit", "expression-unit", "package-unit", "integer-token",
        "float-token", "character-token", "operator-token", "trivia-token", "invalid-token", "eof-token",
        "line-comment-token", "block-comment-token", "declaration-body", "declaration-extension",
        "constant-signature")},
}


def expression(body):
    tokens = TOKEN.findall(body)
    if "".join(tokens) != body:
        raise FormatError(f"invalid EBNF character in {body}")
    tokens = iter([*(token for token in tokens if not token.isspace()), None])
    current = next(tokens)

    def take():
        nonlocal current
        token = current
        current = next(tokens, None)
        return token

    def alternatives():
        choices = [sequence()]
        while current == "|":
            take()
            choices.append(sequence())
        return ("choice", choices)

    def sequence():
        items = [term()]
        while current == ",":
            take()
            items.append(term())
        return ("sequence", items)

    def term():
        token = take()
        groups = {"(": (")", "group"), "[": ("]", "optional"), "{": ("}", "repeat")}
        if token in groups:
            closing, kind = groups[token]
            nested = alternatives()
            if take() != closing:
                raise FormatError(f"expected {closing} in {body}")
            return (kind, nested)
        if token and token.startswith(('"', '@"')):
            return ("contextual" if token.startswith('@') else "literal", json.loads(token.lstrip('@')))
        if token and token.startswith("<"):
            return ("external", token[1:-1])
        if token and token[0].islower():
            return ("reference", token)
        raise FormatError(f"expected EBNF term in {body}")

    result = alternatives()
    if current is not None:
        raise FormatError(f"unexpected EBNF token {current}")
    return result


def nodes(node):
    kind, value = node
    yield node
    for child in value if kind in {"choice", "sequence"} else [value] if kind in {"group", "optional", "repeat"} else []:
        yield from nodes(child)


def matches(grammar, rule, tokens):
    active = set()

    @lru_cache(None)
    def reference(name, start):
        key = (name, start)
        if key in active:
            raise FormatError(f"left recursion in {name}")
        active.add(key)
        try:
            return visit(grammar[name], start)
        finally:
            active.remove(key)

    def visit(node, start):
        kind, value = node
        if kind == "reference":
            return reference(value, start)
        if kind == "choice":
            return {end for branch in value for end in visit(branch, start)}
        if kind == "sequence":
            ends = {start}
            for item in value:
                ends = {end for offset in ends for end in visit(item, offset)}
            return ends
        if kind == "group":
            return visit(value, start)
        if kind == "optional":
            return {start} | visit(value, start)
        if kind == "repeat":
            ends, pending = {start}, {start}
            while pending:
                pending = {end for offset in pending for end in visit(value, offset)} - ends
                ends.update(pending)
            return ends
        if start == len(tokens):
            return set()
        try:
            accepted = EXTERNAL[value](tokens[start]) if kind == "external" else value == tokens[start]
        except ValueError:
            accepted = False
        return {start + 1} if accepted else set()

    return len(tokens) in reference(rule, 0)


def check(root):
    directory = root / "Documentation/Specification"
    data = json.loads((directory / "Conformance.json").read_text(encoding="utf-8"))
    if (data["Edition"], data["GrammarVersion"]) != (1, "1.0"):
        raise FormatError("unsupported specification edition or grammar version")
    rules, grammar = {}, {}
    for file, domain in (("LexicalGrammar.ebnf", "L"), ("KernelGrammar.ebnf", "KC"), ("PackageGrammar.ebnf", "P")):
        for line in (directory / file).read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            match = RULE.fullmatch(line)
            if not match:
                raise FormatError(f"{file}: invalid production {line}")
            identifier, name, body = match.groups()
            if identifier[0] not in domain or identifier in rules or name in grammar:
                raise FormatError(f"{file}: duplicate or misplaced production {identifier} {name}")
            rules[identifier], grammar[name] = name, expression(body)
    for name, tree in grammar.items():
        for kind, value in nodes(tree):
            if kind == "reference" and value not in grammar or kind == "external" and value not in EXTERNAL:
                raise FormatError(f"{name}: undefined grammar symbol {value}")
    if rules.keys() != data["Examples"].keys():
        raise FormatError("every grammar production needs positive and negative examples")
    for identifier, example in data["Examples"].items():
        for kind, expected in (("Valid", True), ("Invalid", False)):
            if matches(grammar, rules[identifier], example[kind]) != expected:
                raise FormatError(f"{identifier}: {kind} example disagrees with the grammar")
    for source, expected in data["ManifestSemantics"]:
        lexemes = MANIFEST_TOKEN.findall(source)
        tokens = [token for token in lexemes if not token.isspace() and not token.startswith("//")]
        if "".join(lexemes) != source or not matches(grammar, "configuration-file", tokens):
            raise FormatError("S001: semantic example must first pass the configuration grammar")
        try:
            Parser(Path("Example.rxp"), source.encode()).manifest()
            observed = True
        except FormatError:
            observed = False
        if observed != expected:
            raise FormatError("S001: manifest example disagrees with the bootstrap parser")
    examples = root / "Examples"
    paths = set()
    for path in examples.rglob("*"):
        relative = path.relative_to(examples)
        if path.is_file() and "Build" not in relative.parts and (
            path.suffix in {".rx", ".rxp"} or relative.as_posix() == "Interactive.txt"
        ):
            paths.add(relative.as_posix())
    assignments = data["SourceExamples"]
    missing = paths - assignments.keys()
    stale = assignments.keys() - paths
    if missing or stale:
        raise FormatError(f"example rule assignments differ from source files: "
                          f"missing {sorted(missing)}, stale {sorted(stale)}")
    for path, identifiers in assignments.items():
        if not identifiers or len(identifiers) != len(set(identifiers)) or set(identifiers) - rules.keys():
            raise FormatError(f"{path}: expected distinct, registered specification rule identifiers")
    return {"Edition": data["Edition"], "GrammarVersion": data["GrammarVersion"], "Productions": len(rules),
            "GrammarExamples": 2 * len(rules), "SemanticExamples": len(data["ManifestSemantics"]),
            "SourceExamples": len(assignments)}


def check_frontend_overlap(seed, self_host, work, c_flags):
    fixtures = (
        ("Function Main(): Int32 { Return 42; }", True),
        ("Function Identity(value: Int32): Int32 { Return value; } "
         "Function Main(): Int32 { Var result = Identity(42); Return result; }", True),
        ("Function Main(): Int32 { If (True) { Return 42; } Return 0; }", True),
        ("Function Main(): Int32 { Return 2147483648; }", False),
        ("Function Main(): Int32 { Return Main(1 2); }", False),
        ("Function Main(): Int32 { Return 42 }", False),
        ("Function Main(): Int32 { Return True; }", False),
    )
    work.mkdir()
    source, ir = work / "Grammar.rx", work / "Grammar.ll"
    for program, expected in fixtures:
        data = program.encode("ascii")
        source.write_bytes(data)
        seed_run = subprocess.run([seed, source, ir], capture_output=True, timeout=30)
        translated = subprocess.run([self_host], input=data, capture_output=True, timeout=30)
        if translated.returncode == 0:
            translated = subprocess.run(["clang", *c_flags, "-x", "c", "-", "-fsyntax-only"],
                                        input=translated.stdout, capture_output=True, timeout=30)
        if (seed_run.returncode == 0, translated.returncode == 0) != (expected, expected):
            raise FormatError(f"shared grammar fixture disagrees with a frontend: {program}\n"
                              f"Seed: {seed_run.stderr.decode(errors='replace')}\n"
                              f"SelfHost: {translated.stderr.decode(errors='replace')}")
    return len(fixtures)
