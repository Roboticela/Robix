"""Compile a Robix package once and call it through a managed package declaration."""
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    command = [sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build, "compile"]

    def run(*arguments, status=0):
        result = subprocess.run(arguments, capture_output=True, text=True, timeout=60)
        assert result.returncode == status, (result.args, result.stdout, result.stderr)
        return result

    implementation = work / "Implementation.rx"
    implementation.write_text("""Package Demo.Provider Version "1.0.0" Edition "1";
Function Adjust(number: Int32, increase: Bool): Int32 {
    If (increase) { Return number + 2; }
    Return number;
}
""", encoding="ascii")
    code = work / "Provider.bc"
    run(*command, implementation, code, "--Emit", "bitcode")
    packages = work / "Packages/Demo"
    packages.mkdir(parents=True)
    provider = packages / "Provider.rx"
    provider.write_text("""Package Demo.Provider Version "1.0.0" Edition "1";
Binary Function Adjust(number: Int32, increase: Bool): Int32;
""", encoding="ascii")
    (packages / "Consumer.rx").write_text("""Package Demo.Consumer Version "1.0.0" Edition "1";
Import Demo.Provider;
Function Answer(): Int32 { Return Demo.Provider.Adjust(40, True); }
""", encoding="ascii")
    entry = work / "Application.rx"
    entry.write_text("Import Demo.Consumer; Function Main(): Int32 { Return Demo.Consumer.Answer(); }", encoding="ascii")
    app = work / ("Application.exe" if os.name == "nt" else "Application")
    trusted = ("--TrustPackage", "Demo.Provider")
    assert "Package007" in run(*command, entry, app, "--LinkRobix", code, status=1).stderr
    assert "require LinkRobix" in run(*command, entry, app, *trusted, status=1).stderr
    run(*command, entry, app, *trusted, "--LinkRobix", code)
    run(app, status=42)
    signature = provider.read_text(encoding="ascii")
    for changed_type in ("Int64", "UInt32"):
        provider.write_text(signature.replace("number: Int32", "number: " + changed_type), encoding="ascii")
        passed = run(*command, entry, app, *trusted, "--LinkRobix", code, status=1)
        assert "Native005" in passed.stderr and "incompatible Robix binary definition" in passed.stderr
    provider.write_text(signature, encoding="ascii")
    newer, incompatible = (work / f"{name}.bc" for name in ("Newer", "Incompatible"))
    implementation_text = implementation.read_text(encoding="ascii")
    implementation.write_text(implementation_text.replace('"1.0.0"', '"1.2.0"'), encoding="ascii")
    run(*command, implementation, newer, "--Emit", "bitcode")
    run(*command, entry, app, *trusted, "--LinkRobix", newer)
    run(app, status=42)
    implementation.write_text(implementation_text.replace('"1.0.0"', '"2.0.0"'), encoding="ascii")
    run(*command, implementation, incompatible, "--Emit", "bitcode")
    assert "Native005" in run(*command, entry, app, *trusted, "--LinkRobix", incompatible, status=1).stderr
    run(*command, entry, app, *trusted, "--LinkRobix", code, "--LinkRobix", incompatible)
    run(app, status=42)
    assert "Native002" in run(*command, entry, app, *trusted, "--LinkRobix", code,
                              "--LinkRobix", newer, status=1).stderr

    collision_a, collision_b = (work / f"Collision{side}.bc" for side in ("One", "Two"))
    implementation.write_text('Package Demo.Collision Version "1.0.0" Edition "1";\n'
                              'Namespace Tools { Function Lookup(): Int32 => 1; }\n', encoding="ascii")
    run(*command, implementation, collision_a, "--Emit", "bitcode")
    implementation.write_text('Package Demo.Collision.Tools Version "1.0.0" Edition "1";\n'
                              'Function Lookup(): Int32 => 2;\n', encoding="ascii")
    run(*command, implementation, collision_b, "--Emit", "bitcode")
    collision_module = work / "Collision.ll"
    run("llvm-link", "-S", collision_a, collision_b, "-o", collision_module)
    collision_ir = collision_module.read_text(encoding="ascii")
    for owner_size in (14, 20):
        assert f"Demo.Collision.Tools.Lookup.$pkg${owner_size}$1" in collision_ir
    original = work / "Original.ll"
    run("llvm-dis", code, "-o", original)
    original_ir = original.read_text(encoding="ascii")
    native_symbol = "Demo.Provider.Adjust.$pkg$13$1.$signature$3$5$Int32$4$Bool$5$Int32"
    assert native_symbol in original_ir
    assert run(build / ("Robixc.exe" if os.name == "nt" else "Robixc"), "--Demangle", native_symbol).stdout.strip() == (
        "Demo.Provider.Adjust(Int32, Bool) -> Int32")
    invalid = work / "Invalid.ll"
    invalid_code = work / "Invalid.bc"
    for replacement, diagnostic in (
        (re.sub(r'(!"Robix Internal ABI", i32 )\d+', r'\g<1>999', original_ir), "incompatible Robix internal ABI version"),
        (re.sub(r'(?m)^target triple = "[^"]+"', 'target triple = "wasm32-unknown-unknown"', original_ir), "Target002"),
    ):
        assert replacement != original_ir
        invalid.write_text(replacement, encoding="ascii")
        run("llvm-as", invalid, "-o", invalid_code)
        assert diagnostic in run(*command, entry, app, *trusted, "--LinkRobix", invalid_code, status=1).stderr

    native = work / "Native.c"
    native.write_text("int Adjust(int number, _Bool increase) { return number + (increase ? 2 : 0); }\n",
                      encoding="ascii")
    native_code = work / "Native.bc"
    run("clang", "-emit-llvm", "-c", native, "-o", native_code)
    assert "incompatible Robix internal ABI version" in run(
        *command, entry, app, *trusted, "--LinkRobix", native_code, status=1).stderr

    # Foreign ABI attributes also disqualify a definition in a versioned module.
    decorated = re.sub(rf'(define i32 @"?{re.escape(native_symbol)}"?\(i32 [^,]+, i1) ', r'\1 zeroext ', original_ir)
    assert decorated != original_ir
    invalid.write_text(decorated, encoding="ascii")
    run("llvm-as", invalid, "-o", invalid_code)
    assert "incompatible Robix binary definition" in run(
        *command, entry, app, *trusted, "--LinkRobix", invalid_code, status=1).stderr


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
    print("A managed package called a separately compiled Robix bitcode package.")
