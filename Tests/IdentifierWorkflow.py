"""Check identifier validity, contextual spellings and naming diagnostics."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EXT = ".exe" if os.name == "nt" else ""


def verify(build, work):
    work.mkdir()
    source = work / "Identifiers.rx"
    compiler, interpreter, self_host = (build / (name + EXT) for name in ("Robixc", "Robix", "SelfHost"))

    def run(*args, status=0, payload=None):
        result = subprocess.run(args, input=payload, capture_output=True, timeout=30)
        assert result.returncode == status, (args, result.stdout, result.stderr)
        return result

    def diagnostics(text):
        source.write_text(text, encoding="ascii")
        checked = run(compiler, source, "--Verify", "--Json")
        observed = run(interpreter, source, "--Verify", "--Json")
        parse = lambda result: [entry for entry in map(json.loads, result.stderr.splitlines()) if entry["Code"].startswith("03.")]
        assert parse(checked) == parse(observed)
        return parse(checked)

    assert not diagnostics('''Const MAX_64 = 42;
Function ReadHTTPStatus2(httpCode: Int32): Int32 { Return httpCode; }
Function Identity<T>(value: T): T { Return value; }
Function Main(): Int32 { Return ReadHTTPStatus2(Identity<Int32>(MAX_64)); }
''')
    run(interpreter, source, status=42)
    package = work / "Packages/Acme/Names.rx"
    package.parent.mkdir(parents=True)
    package.write_text('''Package Acme.Names Version "1.0.0" Edition "1";
Namespace bad_space {
    Module bad_module { Function get_count(Bad_param: Int32): Int32 { Return Bad_param; } }
}
Namespace Syntax { Function Keep(): Int32 { Return 0; } }
''', encoding="ascii")
    records = diagnostics('''Import Acme.Names;
Const max__count_ = 42;
Function ReadXYZStatus(): Int32 { Return 0; }
Function Count<Const count: Int32>(): Int32 { Return count; }
Extern Cdecl Function foreign_symbol(value: Int32): Int32;
[ExternalName] Function external_hook(value: Int32): Int32 { Return value; }
Function Main(): Int32 { Var Bad_value = max__count_; Return external_hook(Bad_value); }
''')
    warnings = "\n".join(entry["Message"] for entry in records)
    for name in ("bad_space", "bad_module", "Bad_param", "max__count_", "ReadXYZStatus", "Bad_value"):
        assert name in warnings, warnings
    assert all(name not in warnings for name in ("foreign_symbol", "external_hook"))
    assert "try 'GetCount'" in warnings and "try 'MAX_COUNT'" in warnings
    assert sum(entry["Code"] == "03.04" and "'count'" in entry["Message"] for entry in records) == 1

    source.write_text("Function Main(): Int32 { Var Mut = 20; Var mut = 22; Return Mut + mut; }", encoding="ascii")
    run(interpreter, source, status=42)
    report = run(sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "tokens", source)
    assert any(token["Kind"] == "Identifier" and token["Text"] == "Mut" for token in map(json.loads, report.stdout.splitlines()))

    for text, expected in (
        ("Function Main(): Int32 { Var Unsafe = 1; Return 0; }", "Name002"),
        ("Function Main(): Int32 { Var _ = 1; Return 0; }", "Name003"),
        ("Function Main(): Int32 { Var `value` = 1; Return 0; }", "Syntax003"),
        ("Function Main(): Int32 { Var café = 1; Return 0; }", "Encoding004"),
    ):
        source.write_text(text, encoding="utf-8")
        for tool in (compiler, interpreter):
            rejected = run(tool, source, "--Verify", "--Json", status=1)
            assert expected.encode() in rejected.stderr
    rejected = run(self_host, status=1, payload=b"Function Main(): Int32 { Var _ = 1; Return 0; }")
    assert b"reserved keyword" in rejected.stderr


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("Section 2.04 identifiers, naming diagnostics and reserved spellings passed")
