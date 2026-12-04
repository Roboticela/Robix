"""Lossless source trivia consumers backed by the Edition 1 lexer."""
from codecs import BOM_UTF8
import json
from pathlib import Path
import re
import subprocess
import tempfile

from Formats import FormatError, source_role
from Trust import redact


def read(seed, path):
    source_role(path)
    if not path.is_file():
        raise FormatError(f"{path}: expected a regular source file")
    limit = 8 * 1024 * 1024
    with path.open("rb") as stream:
        source = stream.read(limit + 1)
    if len(source) > limit:
        raise FormatError(f"{path}: source exceeds eight MiB")

    # Scan the same immutable bytes that formatting or extraction will consume.
    with tempfile.TemporaryDirectory() as directory:
        snapshot = Path(directory) / path.name
        snapshot.write_bytes(source)
        result = subprocess.run([seed, "--Tokens", snapshot], capture_output=True)
    tokens = [json.loads(line) for line in result.stdout.splitlines()]
    if result.returncode:
        invalid = next((token for token in tokens if token["Kind"] == "Invalid"), None)
        if invalid:
            raise FormatError(f"{path}: byte {invalid['ByteStart']}: [{invalid['Code']}] {invalid['Message']}")
        message = result.stderr.decode("utf-8", errors="replace").strip()
        raise FormatError(f"{path}: {message or 'lexer failed'}")
    if not tokens or tokens[-1]["Kind"] != "EndOfFile" or tokens[-1]["ByteEnd"] != len(source):
        raise FormatError(f"{path}: incomplete token stream")
    return source, tokens


def format_source(source, tokens):
    output = [source[:tokens[0]["ByteStart"]]]
    for token in tokens:
        start, end = token["ByteStart"], token["ByteEnd"]
        raw = source[start:end]
        if token["Kind"] == "Whitespace":
            final_line = raw.rfind(b"\n") + 1
            raw = re.sub(rb"[ \t]+(\r?\n)", rb"\1", raw[:final_line]) + raw[final_line:]
            if end == len(source):
                raw = raw.rstrip(b" \t")
        output.append(raw)
    return b"".join(output)


def documentation(source, tokens):
    groups = []
    for token in tokens:
        if token["Kind"] != "LineComment":
            continue
        start, end = token["ByteStart"], token["ByteEnd"]
        raw = source[start:end]
        if not raw.startswith(b"///") or raw.startswith(b"////"):
            continue
        line_start = source.rfind(b"\n", 0, start) + 1
        prefix = source[line_start:start]
        if line_start == 0:
            prefix = prefix.removeprefix(BOM_UTF8)
        if prefix.strip(b" \t"):
            continue
        text = redact(raw[3:].removeprefix(b" ").decode("utf-8"))
        if groups and re.fullmatch(rb"\r?\n[ \t]*", source[groups[-1]["ByteEnd"]:start]):
            groups[-1]["ByteEnd"] = end
            groups[-1]["Text"] += "\n" + text
        else:
            groups.append({"ByteStart": start, "ByteEnd": end, "Text": text})
    return groups
