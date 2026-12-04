"""Exercise the token model through the inspection and compiler entry points."""
from codecs import BOM_UTF8
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    work.mkdir()
    source = work / "Tokens.rx"

    def tokens(data, status=0):
        source.write_bytes(data)
        result = subprocess.run([sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build,
                                 "tokens", source], capture_output=True, timeout=30)
        assert result.returncode == status, (result.stdout, result.stderr)
        return list(map(json.loads, result.stdout.splitlines()))

    data = BOM_UTF8 + b'''Function function When Version _flag2 123 12.5 "abc" 'x' ''' + b"'''" + (
        b" ( ) [ ] { } , : ; . @ +- != === <> >>= => && ||= ?? 4. .5 // ignore\r\n/*block*/")
    records = tokens(data)
    for index, record in enumerate(records):
        start, end = record["ByteStart"], record["ByteEnd"]
        assert start == (records[index - 1]["ByteEnd"] if index else 3)
        assert data[start:end].decode() == record["Text"]
    observed = [(item["Kind"], item["Text"]) for item in records if item["Kind"] != "Whitespace"]
    assert observed == [
        ("ReservedKeyword", "Function"), ("Identifier", "function"), ("Identifier", "When"),
        ("Identifier", "Version"), ("Identifier", "_flag2"), ("IntegerLiteral", "123"),
        ("FloatingPointLiteral", "12.5"), ("StringLiteral", '"abc"'), ("CharacterLiteral", "'x'"),
        ("CharacterLiteral", "'''"), ("OpenParenthesis", "("), ("CloseParenthesis", ")"),
        ("OpenBracket", "["), ("CloseBracket", "]"), ("OpenBrace", "{"), ("CloseBrace", "}"),
        ("Comma", ","), ("Colon", ":"), ("Semicolon", ";"), ("Dot", "."), ("AttributeMarker", "@"),
        *(("Operator", spelling) for spelling in ("+", "-", "!=", "==", "=", "<", ">", ">", ">=", "=>", "&&", "||", "=", "??")),
        ("IntegerLiteral", "4"), ("Dot", "."), ("Dot", "."), ("IntegerLiteral", "5"),
        ("LineComment", "// ignore"), ("BlockComment", "/*block*/"), ("EndOfFile", "")]

    errors = tokens('9name $ "open\nAfter \'xx\' 界 ; /* open'.encode(), status=1)
    invalid = [record for record in errors if record["Kind"] == "Invalid"]
    assert [item["Text"] for item in invalid] == ["9name", "$", '"open', "'xx'", "界", "/* open"]
    assert invalid[-2]["Code"] == "Encoding004"
    assert any(item["Kind"] == "Identifier" and item["Text"] == "After" for item in errors)
    assert errors[-1]["Kind"] == "EndOfFile"
    assert tokens(b"\xff", status=1) == []
    assert tokens(BOM_UTF8) == [{"Kind": "EndOfFile", "ByteStart": 3, "ByteEnd": 3, "Text": ""}]

    compiler = build / ("Robixc" + EXT)
    source.write_bytes(b"Function Main(): Int32 { Return 5+-2; }")
    subprocess.run([compiler, source, "--Verify"], check=True, timeout=30)
    source.write_bytes(b"Function Main(): Int32 { Return 1wrong; }")
    rejected = subprocess.run([compiler, source, "--Verify"], capture_output=True, timeout=30)
    assert rejected.returncode == 1 and b"Syntax003" in rejected.stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.03 lexical tokens, maximal munch and recovery passed")
