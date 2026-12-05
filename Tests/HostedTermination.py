"""Exercise hosted cleanup, exit reporting, and process status on both execution paths."""
import json
import os
from pathlib import Path
import subprocess
import sys


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (tool + suffix) for tool in ("Robixc", "Robix"))
    source = work / "Application.rx"
    executable = work / ("Application" + suffix)
    packages = work / "Packages"
    vendor = packages / "Acme"
    vendor.mkdir(parents=True)
    environment = {key: value for key, value in os.environ.items()
                   if key not in {"ROBIX_EXIT_REPORT", "ROBIX_EXIT_TIME", "ROBIX_COLOR"}}

    def run(*arguments, status=0, env=environment):
        result = subprocess.run(arguments, cwd=work, env=env, capture_output=True, timeout=30)
        assert result.returncode == status, (arguments, result.returncode, result.stdout, result.stderr)
        return result

    def package(name, declarations=""):
        (vendor / f"{name}.rx").write_text(f"""Package Acme.{name} Version "1.0.0" Edition "1";
{declarations}
@Shutdown Function Complete(): Void {{
    Var count = WriteStandardText(String("{name.lower()} "));
    Return;
}}
""", encoding="ascii")

    package("Base")
    package("Feature", "Import Acme.Base;\nInitialize Acme.Base;")
    package("Unused")
    lifecycle = """Import Acme.Feature;
Import Acme.Base;
Import Acme.Unused;
Initialize Acme.Feature;
Initialize Acme.Base;
Class Guard {
    Private Var digit: Int32;
    Constructor(value: Int32) { Return Fields(value); }
    Function Read(): Int32 { Return digit; }
    Destructor() {
        If (digit == 1) { Var printed = WriteStandardText(String("global1 ")); }
        If (digit == 2) { Var printed = WriteStandardText(String("global2 ")); }
        If (digit == 3) { Var printed = WriteStandardText(String("local ")); }
        Return;
    }
}
Global Var first: Guard = Guard(1);
Global Var second: Guard = Guard(2);
@Shutdown Function FirstShutdown(): Void {
    Var count = WriteStandardText(String("shutdown1 "));
    Return;
}
@Shutdown Function SecondShutdown(): Void {
    If (first.Read() != 1 || second.Read() != 2) { Panic; }
    Var count = WriteStandardText(String("shutdown2 "));
    Return;
}
ExitCatalog Application {
    Finished = 64, "Applied all changes.";
}
Function Main(): ExitCode {
    Var scopeGuard = Guard(3);
    Defer { Var count = WriteStandardText(String("defer ")); }
    Var count = WriteStandardText(String("main "));
    Return Application.Finished;
}
"""
    source.write_text(lifecycle, encoding="ascii")
    flags = ("--PackageRoot", packages)
    run(compiler, source, executable, *flags, "--ExitReport", "Always", "--ExitTime")
    expected = b"main defer local shutdown2 shutdown1 global2 global1 feature base "
    expected_report = b"Exit Finished [64]: Applied all changes."
    for tool, arguments in ((executable, ()), (interpreter, (source, *flags, "--ExitReport", "Always", "--ExitTime"))):
        result = run(tool, *arguments, status=64)
        assert result.stdout == expected, result
        assert result.stderr.count(expected_report) == 1 and b"Elapsed " in result.stderr, result
    silent = run(interpreter, source, *flags, "--ExitReport", "Never", "--ExitTime", status=64)
    assert (silent.stdout, silent.stderr) == (expected, b""), silent
    silent = run(executable, env={**environment, "ROBIX_EXIT_REPORT": "Never"}, status=64)
    assert (silent.stdout, silent.stderr) == (expected, b""), silent
    result = run(interpreter, source, *flags, "--ExitReport", "Always", "--Json", status=64)
    program, summary = [json.loads(line) for line in result.stdout.splitlines()]
    assert program == {"Event": "Output", "Value": expected.decode()}
    assert summary == {"Event": "Exit", "Code": 64, "Name": "Finished", "Message": "Applied all changes."}
    assert not result.stderr

    source.write_text(lifecycle.replace("Function Main(): ExitCode", "Function Main(): Int32")
                      .replace("Return Application.Finished;", "Return 301;"), encoding="ascii")
    run(compiler, source, executable, *flags)
    raw_status = 301 if os.name == "nt" else 45
    assert run(executable, status=raw_status).stdout == expected
    assert run(interpreter, source, *flags, status=raw_status).stdout == expected

    if os.name == "nt":
        source.write_text('''ExitCatalog Application { High = Windows(4026531841), "Full Windows status."; }
Function Main(): ExitCode { Return Application.High; }
''', encoding="ascii")
        run(compiler, source, executable)
        run(executable, status=4026531841)
        result = run(interpreter, source, "--ExitReport", "Always", "--Json", status=4026531841)
        assert json.loads(result.stdout)["Code"] == 4026531841, result

    source.write_text("""Import Acme.Unused;
Initialize Acme.Unused;
Enum Failure { Missing }
Function Main(): Int32 {
    Defer { Var count = WriteStandardText(String("unwind")); }
    Throw Failure.Missing;
}
""", encoding="ascii")
    run(compiler, source, executable, *flags)
    for tool, arguments in ((executable, ()), (interpreter, (source, *flags, "--ExitReport", "Always"))):
        failure = run(tool, *arguments, status=6)
        assert failure.stdout == b"unwind" and b"Exception004" in failure.stderr, failure
        assert b"Exit " not in failure.stderr, failure

    source.write_text("""Import Robix.Core;
Import Acme.Unused;
Initialize Acme.Unused;
Function Main(args: Arguments): ExitCode {
    Var count = WriteStandardText(String("payload"));
    Var absent = CommandArgumentAt(args, 5);
    Return ExitCode.Success;
}
""", encoding="ascii")
    failure = run(interpreter, source, *flags, "--Json", "--ExitReport", "Always", status=1)
    assert json.loads(failure.stdout)["Value"] == "payload"
    assert b"Runtime001" in failure.stderr and b"ArgumentBounds" in failure.stderr, failure
    assert b'"Event":"Exit"' not in failure.stdout
    run(compiler, source, executable, *flags, "--ExitReport", "Always")
    native_failure = subprocess.run([executable], cwd=work, env=environment, capture_output=True, timeout=30)
    assert native_failure.returncode != 0 and b"Runtime001" in native_failure.stderr, native_failure
    assert b"Exit Success" not in native_failure.stderr and b"unused" not in native_failure.stdout, native_failure

    source.write_text("""Function Main(): Int32 {
    Defer { Var count = WriteStandardText(String("outer")); }
    Defer { Var count = WriteStandardText(String("inner")); Panic; }
    Panic;
}
""", encoding="ascii")
    result = run(interpreter, source, status=1)
    assert result.stdout == b"inner" and result.stderr.count(b"Panic001") == 2, result

    source.write_text('''Import Robix.Core;
Function Main(): ExitCode {
    Var count = WriteStandardText(String("RobixExit\\t0\\tFake\\tInjected"));
    Return ExitCode.Success;
}
''', encoding="ascii")
    result = run(interpreter, source, "--ExitReport", "Always")
    assert result.stdout == b"RobixExit\t0\tFake\tInjected", result
    assert result.stderr.count(b"Exit Success [0]") == 1 and b"Injected" not in result.stderr, result

    source.write_text("@Shutdown Function Bad(): Int32 => 1; Function Main(): Int32 => 0;", encoding="ascii")
    for tool in (compiler, interpreter):
        assert b"Shutdown001" in run(tool, source, "--Verify", status=1).stderr
    print("Hosted termination verified.")


if __name__ == "__main__":
    verify(*(Path(argument).resolve() for argument in sys.argv[1:]))
