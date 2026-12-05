"""Describe published changes from Git history and shipped Robix package declarations."""
import json
import re
import subprocess


BUILTIN = "Packages/Builtin"
TOKENS = re.compile(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|[A-Za-z_]\w*|=>|[^\s]')
IDENTIFIER = re.compile(r"[A-Za-z_]\w*\Z")
SCOPES = {"Namespace", "Module", "Class", "Struct", "Interface"}
NONPUBLIC = {"Internal", "Private", "Protected"}


def git(*args):
    return subprocess.check_output(["git", *args]).decode("utf-8")


def functions(source):
    tokens = [match.group() for match in TOKENS.finditer(source) if not match.group().startswith(("//", "/*"))]
    scopes = []
    pending = None
    public = True
    result = set()
    for index, token in enumerate(tokens):
        if token == "{":
            scopes.append(pending)
            pending = None
            public = True
        elif token == "}":
            if scopes:
                scopes.pop()
            public = True
        elif token == ";":
            pending = None
            public = True
        elif None not in scopes and index + 1 < len(tokens):
            name = tokens[index + 1]
            if token in NONPUBLIC:
                public = False
            elif token in SCOPES and IDENTIFIER.fullmatch(name):
                pending = name if public else None
            elif token == "Function" and IDENTIFIER.fullmatch(name):
                if public:
                    end = index + 2
                    while end < len(tokens) and tokens[end] not in {"{", ";", "=>"}:
                        end += 1
                    signature = " ".join(tokens[index + 2:end])
                    signature = re.sub(r"\s+([(),:>])", r"\1", signature)
                    signature = re.sub(r"([(<])\s+", r"\1", signature).replace(" <", "<")
                    result.add(".".join([*scopes, name]) + signature)
                pending = None
                public = True
    return result


def packages(revision):
    files = git("ls-tree", "-r", "-z", "--name-only", revision, "--", BUILTIN).split("\0")
    catalog_path = f"{BUILTIN}/Catalog.json"
    if catalog_path not in files:
        return {}
    catalog = json.loads(git("show", f"{revision}:{catalog_path}"))
    result = {}
    for item in catalog:
        if item["Status"] != "Available":
            continue
        name = item["Name"]
        prefix = f"{BUILTIN}/{item.get('Directory', name)}/"
        sources = {}
        for path in files:
            if path.startswith(prefix) and path.endswith(".rx") and not path.endswith(".test.rx"):
                source = git("show", f"{revision}:{path}")
                if re.search(rf"(?m)^\s*Package\s+{re.escape(name)}\s", source):
                    sources[path] = source
        result[name] = (item, sources, set().union(*(functions(code) for code in sources.values())))
    return result


def package_changes(before, after):
    added, changed, removed = [], [], []

    def detail(point, signatures):
        return point + "".join(f"\n  - `{signature}`" for signature in sorted(signatures))

    for name in sorted(before.keys() | after.keys()):
        old_item, old_sources, old_functions = before.get(name, ({}, {}, set()))
        new_item, new_sources, new_functions = after.get(name, ({}, {}, set()))
        gained, lost = new_functions - old_functions, old_functions - new_functions
        if name not in before:
            added.append(detail(f"Added the `{name}` package ({new_item['Domain']}).", gained))
        elif name not in after:
            removed.append(detail(f"Removed the `{name}` package.", lost))
        else:
            if gained:
                added.append(detail(f"Added functions to `{name}`.", gained))
            if lost:
                removed.append(detail(f"Removed functions from `{name}`.", lost))
            if (old_sources, old_item) != (new_sources, new_item) and not (gained or lost):
                changed.append(f"Updated the `{name}` package.")
    return added, changed, removed


def render(repository, target, previous=None):
    baseline = f"refs/tags/{previous}" if previous else None
    added, changed, removed = package_changes(packages(baseline) if baseline else {}, packages(target))
    if baseline:
        history = git("log", "--no-merges", "--max-count=50", "--format=%h%x09%s", f"{baseline}..{target}")
        for line in history.splitlines():
            commit, subject = line.split("\t", 1)
            bullet = f"{subject} ([`{commit}`](https://github.com/{repository}/commit/{commit}))"
            if re.match(r"^(remove|delete|drop)\b", subject, re.IGNORECASE):
                removed.append(bullet)
            elif re.match(r"^(add\b|feat(?:\([^)]*\))?!?:)", subject, re.IGNORECASE):
                added.append(bullet)
            else:
                changed.append(bullet)
        compare = f"https://github.com/{repository}/compare/{previous}...{target}"
        footer = f"[Full comparison from {previous}]({compare})"
    else:
        added.insert(0, "Initial Windows and Linux distributions for x64 and ARM64, with the Robix compiler, interpreter, and bundled packages.")
        footer = f"[Release source](https://github.com/{repository}/tree/{target})"
    sections = ["## What's changed"]
    for title, entries in (("Added", added), ("Changed", changed), ("Removed", removed)):
        if entries:
            sections.append(f"### {title}\n\n" + "\n".join(f"- {entry}" for entry in entries))
    if not (added or changed or removed):
        sections.append("- No changes from the previous release.")
    return "\n\n".join([*sections, footer])
