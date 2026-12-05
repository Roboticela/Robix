"""Verify Robix application exit statuses and hosted and freestanding reporting."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys


def launch(*args, status, environment=None):
    result = subprocess.run(args, capture_output=True, text=True, timeout=25, env=environment)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def verify(compiler, interpreter, work):
    work.mkdir()
    source = work / "Application.rx"
    executable = work / ("Application" + compiler.suffix)
    environment = {key: value for key, value in os.environ.items()
                   if key not in {"ROBIX_EXIT_REPORT", "ROBIX_EXIT_TIME", "ROBIX_COLOR", "NO_COLOR"}}

    for body, status in (("Class Application { Static Function Main(): Int32 { Return 42; } }", 42),
                         ("Import Robix.Core; Class Application { Static Function Main(): ExitCode { Return ExitCode.Success; } }", 0)):
        source.write_text(body, encoding="ascii")
        launch(interpreter, source, status=status)
        launch(compiler, source, executable, status=0)
        launch(executable, status=status)
    for body, code in (
        ("Class Application { Private Static Function Main(): Int32 { Return 0; } }", "Exit005"),
        ("Class Application { Static Function Main(): Bool { Return True; } }", "Exit005"),
        ("Class A { Static Function Main(): Int32 { Return 0; } } "
         "Class B { Static Function Main(): Int32 { Return 0; } }", "Unit004"),
        ("Class Application { Static Function Main(): Int32 { Return 0; } } Function Main(): Int32 => 0;", "Unit004"),
    ):
        source.write_text(body, encoding="ascii")
        for tool in (compiler, interpreter):
            assert code in launch(tool, source, "--Verify", status=1).stderr

    body = ("Function Main(args: Arguments): Int32 { "
            'If (CommandArgumentCount(args) != 2) { Return 3; } '
            'If (CommandArgumentAt(args, 0) != String("--flag") || CommandArgumentAt(args, 1) != String("with spaces")) { Return 4; } '
            "Return 42; }")
    for program in (body, "Class Application { Static " + body + " }"):
        source.write_text(program, encoding="ascii")
        launch(interpreter, source, "--", "--flag", "with spaces", status=42)
        launch(compiler, source, executable, status=0)
        launch(executable, "--flag", "with spaces", status=42)
        launch(interpreter, source, status=3)
    source.write_text("""Function Main(args: Arguments): Int32 {
    If (CommandArgumentCount(args) == 0) { Return 42; }
    Return 1;
}
""", encoding="ascii")
    module = work / "NoArguments.ll"
    launch(compiler, source, module, "--Emit", "IR", status=0)
    module.write_text(module.read_text(encoding="ascii").replace("@main(", "@RobixEntry("), encoding="ascii")
    launcher = work / "Launcher.c"
    launcher.write_text("extern int RobixEntry(int, char **);\nint main(void) { return RobixEntry(0, 0); }\n",
                        encoding="ascii")
    launch("clang", module, launcher, "-o", executable, status=0)
    launch(executable, status=42)
    source.write_text("Function Main(args: Arguments): Int32 { Var text = CommandArgumentAt(args, -1); Return 42; }",
                      encoding="ascii")
    assert "ArgumentBounds" in launch(interpreter, source, "--Json", status=1).stderr

    source.write_text("""Import Robix.Core;
ExitCatalog Application {
    MissingConfiguration = 64, "The application has no configuration.";
}
ExitMessage ExitCode.Success = "Ready for use.";
Function Calculate(): Int32 { Return 42; }
Function Main(): ExitCode {
    Var result = ExitCode.Success;
    If (result.Code == UInt32(0)) { Return result; }
    Return Application.MissingConfiguration;
}
""", encoding="ascii")
    compiled = launch(compiler, source, executable, "--ExitReport", "Always", "--ExitTime", "--Color", "Always",
                      environment=environment, status=0)
    assert "Exit001" not in compiled.stderr
    native = launch(executable, environment=environment, status=0)
    assert not native.stdout and "Success" in native.stderr and "[\x1b[93m0" in native.stderr
    assert "Ready for use." in native.stderr and re.search(r"Elapsed \d+ ms", native.stderr), native.stderr
    silent = launch(executable, environment={**environment, "ROBIX_EXIT_REPORT": "Never"}, status=0)
    assert not silent.stdout and not silent.stderr
    interpreted = launch(interpreter, source, "--ExitReport", "Always", "--ExitTime", "--Json",
                         "--Color", "Always", status=0)
    assert not interpreted.stderr, interpreted.stderr
    summary = json.loads(interpreted.stdout)
    assert summary["Event"] == "Exit" and summary["Code"] == 0
    assert summary["Name"] == "Success" and summary["Message"] == "Ready for use."
    assert summary["ElapsedMilliseconds"] >= 0
    human = launch(interpreter, source, "--ExitReport", "Always", "--Color", "Always", status=0)
    assert "\x1b[96mExit" in human.stdout + human.stderr and "Ready for use." in human.stdout + human.stderr
    assert not launch(interpreter, source, "--Json", status=0).stdout
    assert not launch(interpreter, source, "--ExitReport", "Never", "--ExitTime", status=0).stdout
    source.write_text("Import Robix.Core; Function Main(): ExitCode { Panic; }", encoding="ascii")
    failed = launch(interpreter, source, "--ExitReport", "Always", "--Json", status=1)
    assert not failed.stdout and json.loads(failed.stderr)["Code"] == "Panic001"

    source.write_text("""ExitCatalog Application {
    MissingConfiguration = 64, "The application has no configuration.";
}
Function Main(): ExitCode { Return Application.MissingConfiguration; }
""", encoding="ascii")
    launch(compiler, source, executable, environment=environment, status=0)
    native = launch(executable, environment=environment, status=64)
    assert not native.stdout and not native.stderr
    interpreted = launch(interpreter, source, "--ExitReport", "Always", "--Json", status=64)
    assert json.loads(interpreted.stdout) == {
        "Event": "Exit", "Code": 64, "Name": "MissingConfiguration",
        "Message": "The application has no configuration."}

    platform = "Windows" if os.name == "nt" else "Posix"
    status = 301 if os.name == "nt" else 143
    other = "Posix" if os.name == "nt" else "Windows"
    source.write_text(f"""ExitCatalog Application {{
    FirstPlatform = {platform}({status}), "An operating-system status.";
    OtherPlatform = {other}(142), "Another target.";
}}
Function Main(): ExitCode {{ Return Application.FirstPlatform; }}
""", encoding="ascii")
    launch(compiler, source, executable, status=0)
    launch(executable, status=status)
    launched = launch(interpreter, source, "--ExitReport", "Always", "--Json", status=status)
    assert json.loads(launched.stdout)["Code"] == status
    source.write_text(source.read_text().replace("Return Application.FirstPlatform", "Return Application.OtherPlatform"))
    assert "[Exit004]" in launch(compiler, source, "--Verify", status=1).stderr

    source.write_text("Function Main(): Int32 { Return 42; }", encoding="ascii")
    assert "[Exit001]" in launch(compiler, source, "--Verify", status=0).stderr
    assert "Exit001" not in launch(interpreter, source, "--Verify", status=0).stderr
    launch(interpreter, source, status=42)
    source.write_text("Return 42;", encoding="ascii")
    assert "[Exit001]" in launch(compiler, source, "--Verify", "--Script", status=0).stderr
    for text, code in [
        ("Function Main(): Bool { Return True; }", "Exit005"),
        ("Import Robix.Core; Function Main(): ExitCode { Return 0; }", "Type001"),
        ('ExitCatalog Test { Reserved = 2, "Reserved"; } Function Main(): Int32 { Return 0; }', "Exit003"),
        ('ExitCatalog Test { TooHigh = 126, "Reserved"; } Function Main(): Int32 { Return 0; }', "Exit003"),
        ('ExitCatalog Test { First = 64, "A"; Second = 64, "B"; } Function Main(): Int32 { Return 0; }', "Exit006"),
    ]:
        source.write_text(text, encoding="ascii")
        assert f"[{code}]" in launch(compiler, source, "--Verify", status=1).stderr

    source.write_text("""Extern Function Capture(status: Int32): Void;
Function Finish(status: Int32): Void { Unsafe(Capture(status)); Return; }
TerminationHandler Finish;
Function Start(): Void { Terminate(42); }
""", encoding="ascii")
    obj = work / "Firmware.o"
    launch(compiler, source, obj, "--Freestanding", "--Emit", "Object", status=0)
    symbols = launch("llvm-nm", "--undefined-only", obj, status=0).stdout
    assert "rx_Capture" in symbols and "rx_RobixExit" not in symbols
    shim = work / "Probe.c"
    shim.write_text("""#include <stdlib.h>
extern void start(void) __asm__("Robix.Start");
void rx_Capture(int status) { exit(status); }
int main(void) { start(); return 1; }
""", encoding="ascii")
    launch("clang", shim, obj, "-o", executable, status=0)
    launch(executable, status=42)
    source.write_text(source.read_text().replace("Terminate(42);", "Panic;"))
    launch(compiler, source, obj, "--Freestanding", "--Emit", "Object", status=0)
    launch("clang", shim, obj, "-o", executable, status=0)
    launch(executable, status=6)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 18 application exit checks passed")
