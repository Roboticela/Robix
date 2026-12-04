"""Exercise comments through the compiler, self-hosted lexer and source tools."""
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
    source = work / "Comments.rx"
    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)

    def run(*args, status=0, payload=None):
        result = subprocess.run(args, input=payload, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result.stdout, result.stderr

    compiler, interpreter, self_host = (build / (name + EXT) for name in ("Robixc", "Robix", "SelfHost"))
    data = BOM_UTF8 + (b"/// A description  \r\n\t/// A second line\r\n"
                      b"//// ordinary\r\n \t\r\n/// A separate group\r\n"
                      b'Function AddressText(): Ptr { Return "https://host/*path*/"; } /// inline\r\n'
                      b'Function Main(): Int32 {  \r\n'
                      b'    Var/* { ( /* still text */value = 42; \t\r\n'
                      b'    Return value;\r\n}\r\n// Final line and literal-looking "text"  ')
    source.write_bytes(data)
    run(compiler, source, "--Verify")
    run(interpreter, source, status=42)
    run(self_host, payload=data)

    def token_content():
        stdout, _ = run(*cli, "tokens", source)
        return [(item["Kind"], item["Text"]) for item in map(json.loads, stdout.splitlines())
                if item["Kind"] != "Whitespace"]

    original = token_content()
    assert ("StringLiteral", '"https://host/*path*/"') in original
    assert ("BlockComment", "/* { ( /* still text */") in original
    stdout, _ = run(*cli, "documentation-comments", source)
    groups = json.loads(stdout)
    assert [item["Text"] for item in groups] == ["A description  \nA second line", "A separate group"]
    assert groups[0]["ByteStart"] == len(BOM_UTF8)
    assert data[groups[0]["ByteStart"]:groups[0]["ByteEnd"]].endswith(b"/// A second line")
    run(*cli, "format", source, "--Check", status=1)
    formatted, _ = run(*cli, "format", source)
    assert formatted == data.replace(b" \t\r\n", b"\r\n").replace(b"{  \r\n", b"{\r\n")
    assert source.read_bytes() == data
    source.write_bytes(formatted)
    assert token_content() == original
    run(*cli, "format", source, "--Check")
    run(interpreter, source, status=42)

    source.write_bytes(b"// first line\n/* unclosed {\n")
    assert b"Comments.rx:2:1" in run(compiler, source, "--Verify", status=1)[1]
    assert b"unterminated block comment" in run(self_host, status=1, payload=source.read_bytes())[1]
    assert b"Syntax003" in run(*cli, "format", source, status=1)[1]


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.08 comments, documentation trivia and lossless formatting passed")
