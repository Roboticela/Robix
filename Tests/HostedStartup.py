"""Verify hosted startup through the public compiler and interpreter."""
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler = build / ("Robixc" + suffix)
    interpreter = build / ("Robix" + suffix)
    source = work / "Startup.rx"
    executable = work / ("Startup" + suffix)
    module = work / "Startup.ll"
    packages = work / "Packages"
    vendor = packages / "Acme"
    vendor.mkdir(parents=True)
    environment = dict(os.environ, ROBIX_STARTUP_TEST="configured")

    def launch(*args, status=0, data=b"", env=environment):
        result = subprocess.run(args, input=data, capture_output=True, env=env, timeout=30)
        assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
        return result

    def package(name, contents):
        (vendor / f"{name}.rx").write_text(
            f'Package Acme.{name} Version "1.0.0" Edition "1";\n' + contents, encoding="ascii")

    package("Base", """@Startup Function Prepare(): Void {
    Var written = WriteStandardText(String("base "));
    Return;
}
""")
    package("Feature", """Import Acme.Base;
Initialize Acme.Base;
@Startup Function Prepare(): Void {
    Var written = WriteStandardText(String("feature "));
    Return;
}
""")
    package("Unused", """@Startup Function Prepare(): Void {
    Var written = WriteStandardText(String("unused "));
    Return;
}
""")
    source.write_text("""Import Acme.Feature;
Import Acme.Base;
Import Acme.Unused;
Initialize Acme.Feature;
Initialize Acme.Base;
Function First(): Int32 {
    Var written = WriteStandardText(String("global "));
    Return 40;
}
Global Var initial: Int32 = First();
Global Var final: Int32 = initial + 2;
@Startup Function Prepare(): Void {
    Var written = WriteStandardText(String("constructor "));
    Return;
}
Function Main(args: Arguments): Int32 {
    If (CommandArgumentCount(args) != 1 || CommandArgumentAt(args, 0) != String("with spaces")) { Return 7; }
    If (EnvironmentValue(String("ROBIX_STARTUP_TEST")) == Null) { Return 8; }
    If (ReadStandardCharacter() != 120 || ReadStandardCharacter() != -1) { Return 9; }
    Var written = WriteStandardText(String("main"));
    Return final;
}
""", encoding="ascii")
    flags = ("--PackageRoot", packages)
    report = launch(compiler, source, executable, "--MemoryReport", *flags)
    assert b"Hosted startup global bytes=8, initializer calls=5" in report.stderr, report.stderr
    assert b"[Exit001]" in report.stderr, report.stderr
    expected = b"base feature global constructor main"
    assert launch(executable, "with spaces", status=42, data=b"x").stdout == expected
    result = launch(interpreter, source, *flags, "--", "with spaces", status=42, data=b"x")
    assert result.stdout == expected and b"[Exit001]" not in result.stderr, result
    missing = environment.copy()
    missing.pop("ROBIX_STARTUP_TEST")
    launch(executable, "with spaces", status=8, env=missing)
    launch(interpreter, source, *flags, "--", "with spaces", status=8, env=missing)
    for tool in (compiler, interpreter):
        launch(tool, source, "--Verify", *flags)
    launch(compiler, source, module, "--Emit", "IR", *flags)
    ir = module.read_text(encoding="ascii")
    assert "define i32 @main(i32 %argc, ptr %argv)" in ir
    assert "define internal i32 @Robix.Main(" in ir
    assert "call i32 @rx_RobixHostedStart(i32 3)" in ir
    launcher = work / "Launcher.c"
    launcher.write_text("""extern int RobixEntry(int, char **);
static unsigned writes;
int rx_RobixHostedStart(unsigned streams) { return streams == 3 && writes == 0 ? 27 : 28; }
int rx_RobixReadStandardCharacter(void) { return -1; }
int rx_RobixWriteStandardText(const char *text) { ++writes; return text[0]; }
const char *rx_RobixEnvironmentValue(const char *name) { return name; }
int main(void) { int status = RobixEntry(1, 0); return writes == 0 ? status : 29; }
""", encoding="ascii")
    # Compile directly with the seed for a C startup-failure fixture without trace instrumentation.
    raw = work / "BareStartup.ll"
    launch(build / ("Seed" + suffix), *flags, source, raw)
    module.write_text(raw.read_text(encoding="ascii").replace("@main(", "@RobixEntry("), encoding="ascii")
    launch("clang", module, launcher, "-o", executable)
    launch(executable, status=27)

    source.write_text("""Import Acme.Unused;
Function Main(): Int32 { Return 42; }
""", encoding="ascii")
    launch(compiler, source, module, "--Emit", "IR", *flags)
    assert "call i32 @rx_RobixHostedStart(" not in module.read_text(encoding="ascii")
    assert launch(interpreter, source, *flags, status=42).stdout == b""

    source.write_text("""Global Var result: Int32 = 42;
Return result;
""", encoding="ascii")
    launch(interpreter, source, "--Script", status=42)
    launch(compiler, source, executable, "--Script")
    launch(executable, status=42)

    source.write_text("""Import Robix.Core;
Function AllocateValue(): Int32 {
    Var cell = Own(42);
    Return ReadCell(cell);
}
Global Var result: Int32 = AllocateValue();
@Startup Function Prepare(): Void {
    If (result != 42) { Panic; }
    Return;
}
Function Main(): ExitCode { Return ExitCode.Success; }
""", encoding="ascii")
    launch(compiler, source, executable)
    launch(executable)
    launch(interpreter, source)

    source.write_text("""@Startup Function Prepare(): Void { Panic; }
Function Main(): Int32 { Return 42; }
""", encoding="ascii")
    launch(compiler, source, executable)
    failed = subprocess.run([executable], capture_output=True, cwd=work, timeout=30)
    assert failed.returncode not in (0, 42) and b"Panic001" in failed.stderr, failed
    assert b"Panic001" in launch(interpreter, source, "--Json", status=1).stderr

    for program, diagnostic in (
        ("Initialize Acme.Missing; Function Main(): Int32 => 0;", b"Startup004"),
        ("@Startup Function Prepare(): Int32 => 1; Function Main(): Int32 => 0;", b"Startup003"),
        ("Global Var result: Int32 = 42; Const RESULT = result; Function Main(): Int32 => 0;", b"Binding004"),
        ("Global Var result: Int32 = 42; Function Main(): Int32 { result = 0; Return result; }", b"Binding003"),
    ):
        source.write_text(program, encoding="ascii")
        for tool in (compiler, interpreter):
            result = launch(tool, source, "--Verify", status=1)
            assert diagnostic in result.stderr, result.stderr
    print("Hosted startup verified.")


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
