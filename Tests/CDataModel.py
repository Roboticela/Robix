"""Compare standard C scalars and Robix aliases with Clang for registered targets."""
import json
import os
from pathlib import Path
import platform
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Bootstrap"))
from Targets import TARGETS, llvm_triple


def verify(build, work):
    work.mkdir()
    c_types = {
        "Int": "int", "UInt": "unsigned int", "Long": "long", "ULong": "unsigned long",
        "Pointer": "void *", "Char": "char", "SignedChar": "signed char",
        "UnsignedChar": "unsigned char", "Bool": "_Bool", "Size": "__SIZE_TYPE__",
        "PtrDiff": "__PTRDIFF_TYPE__", "WChar": "__WCHAR_TYPE__", "LongDouble": "long double",
        "Short": "short", "UShort": "unsigned short", "LongLong": "long long",
        "ULongLong": "unsigned long long",
    }
    layout = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "target-layout")
    for target in TARGETS.values():
        abi = json.loads(subprocess.check_output([*layout, "--Target", target.name], text=True))["CAbi"]
        expected_long = 4 if target.system == "Windows" else 8
        assert abi["DataModel"] == ("LLP64" if expected_long == 4 else "LP64")
        assert abi["Types"]["Long"]["Size"] == expected_long
        assert abi["Enum"] == "ExplicitUnderlyingType"
        checks = []
        for name, c_type in c_types.items():
            row = abi["Types"][name]
            checks.append(f'_Static_assert(sizeof({c_type}) == {row["Size"]}, "sizeof {name}");')
            checks.append(f'_Static_assert(_Alignof({c_type}) == {row["Alignment"]}, "alignof {name}");')
            robix_type = row["RobixType"] or ""
            if robix_type.startswith(("Int", "UInt", "ISize", "USize")):
                test = "<" if robix_type.startswith("I") else ">"
                checks.append(f'_Static_assert(({c_type})-1 {test} ({c_type})0, "signedness {name}");')
        mantissa = {"double": 53, "x86_fp80": 64, "fp128": 113}[abi["Types"]["LongDouble"]["LLVMType"]]
        checks.append(f'_Static_assert(__LDBL_MANT_DIG__ == {mantissa}, "long double precision");')
        subprocess.run(["clang", "-target", llvm_triple(target.triple), "-std=c11", "-x", "c", "-fsyntax-only", "-"],
                       input="\n".join(checks), text=True, check=True, timeout=30)

    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "DataModel.rx"
    reference = ROOT / "Packages/Builtin/Robix.Interop/C.test.rx"
    source.write_bytes(reference.read_bytes())
    expected_long = 4 if os.name == "nt" else 8
    signed_char = os.name == "nt" or platform.machine().lower() in {"x86_64", "amd64"}
    declaration = f'StaticAssert(SizeOf(Robix.Interop.CAbi.CLong) == USize({expected_long}), "C long width");\n'
    minimum = "-128" if signed_char else "0"
    declaration += f'StaticAssert(Robix.Interop.CAbi.CChar.Min == Robix.Interop.CAbi.CChar({minimum}), "C char signedness");\n'
    source.write_text(source.read_text().replace("Function Main", declaration + "Function Main"), encoding="ascii")
    subprocess.run([interpreter, source], check=True, timeout=30)
    output = work / ("DataModel" + suffix)
    subprocess.run([compiler, source, output], check=True, timeout=45)
    subprocess.run([output], check=True, timeout=30)

    for bad_source, code in (
        (source.read_text().replace('USize(4), "C int', 'USize(8), "C int'), "Binding004"),
        ("Extern Function Bad(value: Char): Void; Function Main(): Int32 => 0;", "Native003"),
        ("Extern Function Bad(value: Int32?): Void; Function Main(): Int32 => 0;", "Native003"),
    ):
        source.write_text(bad_source, encoding="ascii")
        for tool in (compiler, interpreter):
            result = subprocess.run([tool, source, "--Verify"], capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and code in result.stderr, result.stderr


if __name__ == "__main__":
    verify(*(Path(arg).resolve() for arg in sys.argv[1:]))
    print("C scalar layouts match Clang for six registered targets. Robix ABI checks passed.")
