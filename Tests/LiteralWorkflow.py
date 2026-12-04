"""Check source spelling, static text values, interpolation and diagnostics."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    work.mkdir()
    source = work / "Literals.rx"
    compiler, interpreter = (build / (name + EXT) for name in ("Robixc", "Robix"))

    def run(*args, status=0):
        result = subprocess.run(args, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    source.write_text(r'''Unsafe Extern Function WriteText(text: Ptr): Int32;
Function Main(): Int32 {
    If ('é' != '\u{E9}') { Return 1; }
    If ('\xE9' != 'é') { Return 2; }
    If (Some("") == Null) { Return 3; }
    Var text = "A\"\\\t" r"\n" + $"${(20 + (20 + 2)):X}:${"UTF" "8"}:\${literal}:${'é'}";
    Var first = Unsafe(WriteText(text));
    Var second = Unsafe(WriteText("""first
second"""));
    Return first + second;
}
''', encoding="utf-8")
    program = work / ("Program" + EXT)
    run(compiler, source, program)
    expected = 'A"\\\t\\n2A:UTF8:${literal}:éfirst\nsecond'.encode()
    assert run(program).stdout.replace(b"\r\n", b"\n") == expected
    # The Windows LLVM interpreter cannot execute the host's CRT output bridge.
    # Verify the generated storage in the interpreter without that foreign call.
    source.write_text(source.read_text(encoding="utf-8").split("    Var first =", 1)[0] + '''
    If (Unsafe(Load(text)) != 0x095c2241) { Return 4; }
    Var lines = """first
second""";
    If (Unsafe(Load(lines)) != 0x73726966) { Return 5; }
    Return 0;
}
''', encoding="utf-8")
    run(interpreter, source)

    source.write_text('$"${(1 + 2):d}" r"keep\\n" """line\nend"""', encoding="utf-8")
    records = map(json.loads, run(build / ("Seed" + EXT), "--Tokens", source).stdout.splitlines())
    assert [item["Kind"] for item in records if item["Kind"] != "Whitespace"] == [
        "InterpolatedStringLiteral", "StringLiteral", "StringLiteral", "EndOfFile"]

    for literal, message in (
        ('"unterminated', b"unterminated string"), ("'x", b"unterminated character"),
        ("''", b"one Unicode scalar"), ("'e\u0301'", b"one Unicode scalar"),
        (r"'\u{D800}'", b"invalid literal escape"), (r'"\0"', b"invalid literal escape"),
        (r'"\xG0"', b"invalid literal escape"), ('$"${42:bad}"', b"optional d, x or X"),
    ):
        suffix = "\n" if literal in {'"unterminated', "'x"} else "; Return 0; }"
        source.write_text(f"Function Main(): Int32 {{ Var text = {literal}{suffix}", encoding="utf-8")
        assert message in run(compiler, source, "--Verify", status=1).stderr, literal

    source.write_text('Function Main(): Int32 { Mut Var amount = 1; Var text = $"${amount}"; Return 0; }', encoding="utf-8")
    assert b"requires a compile-time expression" in run(compiler, source, "--Verify", status=1).stderr
    source.write_text('Function Main(): Int32 { Return """first secret\nsecond secret"""; }', encoding="utf-8")
    assert b"secret" not in run(compiler, source, "--Verify", status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.10 string and character literal checks passed")
