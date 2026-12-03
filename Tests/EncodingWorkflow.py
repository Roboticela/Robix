"""Check the Edition 1 source character model through the normal entry points."""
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

    def run(*args, status=0, payload=None):
        result = subprocess.run(args, input=payload, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    def command(*args, **kwargs):
        return run(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, *args, **kwargs)

    compiler, interpreter, self_host = (build / (name + EXT) for name in ("Robixc", "Robix", "SelfHost"))
    source = work / "Encoding.rx"
    valid = BOM_UTF8 + "// café 🌍\r\nFunction Main(): Int32 {\r\n\tReturn 0;\r\n}".encode()
    source.write_bytes(valid)
    run(compiler, source, "--Verify")
    run(interpreter, source)
    run(self_host, payload=valid)
    source.write_bytes(valid.replace(b"\r\n", b"\n") + b"\n// Final comment")
    run(compiler, source, "--Verify")

    prefix = BOM_UTF8 + "// café\r\nFunction Main(): Int32 {\r\n\t/*雪*/ Return ".encode()
    source.write_bytes(prefix + b"True;\r\n}")
    result = run(compiler, source, "--Verify", "--Json", status=1)
    location = next(item["Location"] for item in map(json.loads, result.stderr.splitlines()) if item["Code"] == "Type001")
    assert (location["Line"], location["Column"], location["DisplayColumn"]) == (3, 15, 25), location
    assert (location["ByteStart"], location["ByteEnd"]) == (len(prefix), len(prefix) + 4)
    plain = run(compiler, source, "--Verify", "--Color", "Never", status=1).stderr
    assert b"\\u{96EA}" in plain and b"^^^^" in plain
    source.write_bytes(b"Function Main(): Int32 { Return 0;")
    eof = run(compiler, source, "--Verify", "--Color", "Never", status=1).stderr
    assert b"end of input" in eof and b"^" in eof

    for invalid in (b"\xc0\xaf", b"\xed\xa0\x80", b"\xf4\x90\x80\x80", b"\xf0\x9f", b"\x00", b"\x0c", b"\r",
                    "\u202e".encode(), "\u200b".encode(), BOM_UTF8, "\U0010ffff".encode()):
        malformed = b"// invalid " + invalid
        source.write_bytes(malformed)
        assert b"Encoding001" in run(compiler, source, "--Verify", status=1).stderr
        assert b"Encoding001" in run(interpreter, source, status=1).stderr
        assert b"Encoding001" in run(self_host, payload=malformed, status=1).stderr
    source.write_text("Function Mаin(): Int32 { Return 0; }", encoding="utf-8")  # Cyrillic а
    assert b"Encoding004" in run(compiler, source, "--Verify", status=1).stderr

    packages = work / "Packages"
    packages.mkdir()
    dependency = packages / "Provider.rx"
    dependency.write_bytes(BOM_UTF8 + "// 雪\nFunction Value(): Int32 { Return 0; }".encode())
    source.write_bytes(b"Import Provider; Function Main(): Int32 { Return Value(); }")
    run(interpreter, source)
    dependency.write_bytes(b"// \xff")
    assert b"Provider.rx:1:4" in run(compiler, source, "--Verify", status=1).stderr

    manifest = work / "Manifest/Encoding.rxp"
    manifest.parent.mkdir()
    manifest.write_bytes(BOM_UTF8 + "// café\r\nProject Encoding {}".encode())
    command("check", manifest)
    manifest.write_bytes(b"Project Encoding {}\r")
    assert b"Encoding001" in command("check", manifest, status=1).stderr
    test = work / "Text.test.rx"
    test.write_bytes(valid)
    command("test", test, "--NoCache")
    test.write_bytes(b"// \x81")
    assert b"Encoding001" in command("test", test, "--NoCache", status=1).stdout


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.02 source encoding and diagnostic positions passed")
