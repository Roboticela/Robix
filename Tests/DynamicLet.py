"""Verify Let types, copies and cleanup through the native and interpreted tools."""
import json
from pathlib import Path
import subprocess
import sys


def launch(*args, status, **kwargs):
    result = subprocess.run(args, capture_output=True, text=True, timeout=30, **kwargs)
    assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
    return result


def verify(compiler, interpreter, root):
    root.mkdir()
    source = root / "Dynamic.rx"
    application = root / ("Dynamic" + compiler.suffix)

    def both(program, code, strict=True):
        source.write_text(program, encoding="ascii")
        growth = ("--StrictGrowth", "--StackBudget", "16384") if strict else ()
        launch(compiler, source, application, *growth, status=0)
        launch(application, status=code)
        launch(interpreter, source, *growth, status=code)

    both("""Enum State { Ready, Waiting }
Struct Pair<T> {
    Var first: T;
    Function Read(): T { Return first; }
}
Function Identity(value: Int32): Int32 { Return value; }
Function Flip(): Bool { Return True; }
Function Main(): Int32 {
    Let value = 1;
    If (Flip()) { value = State.Ready; }
    If (IsType(value, State)) {
        If (value == State.Ready) { value = Pair<Int32>(41); }
    }
    Var snapshot = AsType(value, Pair<Int32>);
    value = Identity;
    Var callback = AsType(value, Function(Int32): Int32);
    value = Float64(2.5);
    If (IsType(value, Float64)) {
        If (AsType(value, Float64) == Float64(2.5)) { Return callback(snapshot.Read() + 1); }
    }
    Return 3;
}
""", 42, strict=False)
    both("""Function Main(): Int32 {
    Let current = 0;
    Let saved = False;
    Mut Var index = 0;
    While (index != 3) {
        current = index;
        If (index == 0) { saved = current; }
        index = index + 1;
    }
    current = True;
    If (IsType(current, Bool)) {
        If (current) { Return AsType(saved, Int32) + 42; }
    }
    Return 3;
}
""", 42)
    both("""Enum Failure { Raised }
Class Guard {
    Private Var destination: Ptr;
    Private Var digit: Int32;
    Constructor(address: Ptr, value: Int32) { Return Fields(address, value); }
    Destructor() {
        Unsafe(Store(destination, Unsafe(Load(destination)) * 10 + digit));
        Return;
    }
    Function Read(): Int32 { Return digit; }
}
Function Flip(): Bool { Return True; }
Function Main(): Int32 {
    Var data = Buffer(1);
    Var address = Unsafe(BufferAddress(data));
    Let changing = False;
    If (Flip()) { changing = Guard(address, 1); }
    If (IsType(changing, Guard)) {
        If (changing.Read() != 1) { Return 3; }
    }
    changing = Guard(address, 2);
    changing = 0;
    Try {
        Let third = Guard(address, 3);
        Throw Failure.Raised;
    } Catch (caught: Failure) {
        If (caught == Failure.Raised) { Return BufferRead(data, 0) - 81; }
    }
    Return 3;
}
""", 42)
    for text, required in [
        ("Function Main(): Int32 { Mut Var value = 42; value = True; Return 0; }", "Type001"),
        ("Function Main(): Int32 { Let value = 42; Var loan = Ref(value); Return 0; }", "reference requires"),
        ("Function Main(): Int32 { Var value = 42; Let loan = Ref(value); Return 0; }", "Let003"),
        ("""Class Owner { Destructor() { Return; } }
Function Main(): Int32 { Let owner = Owner(); Let copied = owner; Return 0; }
""", "Let002"),
        ("Function Main(): Int32 { Let value: Int32 = 42; Return 0; }", "Syntax001"),
    ]:
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            assert required in launch(tool, source, "--Verify", status=1).stderr

    source.write_text("""Function Flip(): Bool { Return True; }
Function Main(): Int32 {
    Let value = 42;
    If (Flip()) { value = False; }
    Return AsType(value, Int32);
}
""", encoding="ascii")
    failed = launch(interpreter, source, "--Json", status=1)
    assert any(event["Code"] == "Runtime001" and event["Message"] == "dynamicType"
               for event in map(json.loads, failed.stderr.splitlines())), failed.stderr

    result = launch(interpreter, "--Json", status=0, input=(
        "Let changing = True;\n:Type changing\nchanging = 42\n:Type changing\n:Eval changing\n:Quit\n"))
    events = [(entry["Event"], entry["Value"]) for entry in map(json.loads, result.stdout.splitlines())]
    assert ("Type", "Bool") in events and ("Type", "Int32") in events and ("Result", "42") in events, events


if __name__ == "__main__":
    verify(*(Path(argument) for argument in sys.argv[1:]))
    print("07.19 Let checks passed")
