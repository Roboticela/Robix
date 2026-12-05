"""Verify the Edition 1 syntax registry, activation, and diagnostic boundaries."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def verify(build, work):
    work.mkdir()
    suffix = ".exe" if os.name == "nt" else ""
    compiler, interpreter = (build / (name + suffix) for name in ("Robixc", "Robix"))
    source = work / "Program.rx"

    def run(*args, status=0, message=None):
        result = subprocess.run(args, capture_output=True, text=True, timeout=35)
        assert result.returncode == status, (args, result.returncode, result.stdout, result.stderr)
        if message:
            assert message in result.stderr, result.stderr
        return result

    cli = (sys.executable, "-B", ROOT / "Bootstrap/Build.py", "--BuildDir", build)
    rows = [json.loads(line) for line in run(*cli, "syntax-registry").stdout.splitlines()]
    entries = {row["Word"]: row for row in rows}
    assert len(entries) == len(rows)
    expected = {
        "ControlFlow": "For In Repeat Loop Do", "Patterns": "Match Case Default",
        "DataTypes": "Enum Record Union", "Collections": "CollectionLiteral Comprehension",
        "Exceptions": "Try Catch Finally Throw", "Resources": "Using Defer",
        "Async": "Async Await CancelTask TaskScope Mutex Lock Channel ChannelSend ChannelReceive DetachTask",
        "Iteration": "Iterator Yield", "Contracts": "Requires Ensures Invariant",
        "Extensions": "Extension", "Documentation": "Explain", "Testing": "Test Expect",
        "Metaprogramming": "CompileTime Quote Splice Capture", "Assembly": "Asm", "Interop": "Extern ForeignContract",
    }
    for namespace, words in expected.items():
        assert all(entries[word]["Namespace"] == f"Robix.Language.{namespace}" for word in words.split())
    assert all(row["Version"] == "1.0.0" and row["Edition"] == 1 for row in rows)
    assert entries["For"]["Status"] == "Extension" and entries["Match"]["Status"] == "Legacy"
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Iteration.{Iterator};
Iterator Function Pair(value: Int32): Int32 { Yield value; Yield value + 1; }
Function Main(): Int32 => 42;
''', encoding="ascii")
    run(interpreter, source, status=42)
    ir = work / "Generator.ll"
    run(compiler, source, ir, "--Emit", "IR")
    assert "switch i32 %index" in ir.read_text(encoding="ascii")

    loop = "Function Main(): Int32 { Mut Var answer = 0; For (index In 0..<3) { answer += 14; } Return answer; }"
    source.write_text('LanguageProfile Kernel; Import Syntax Robix.Language.ControlFlow.{For, In} Version "^1.0.0";\n'
                      + loop, encoding="ascii")
    run(interpreter, source, status=42)
    native = work / ("Program" + suffix)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text("LanguageProfile Standard;\n" + loop, encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text(
        "LanguageProfile Kernel; Import Syntax Robix.Language.DataTypes.{Enum}; "
        "Enum Answer { Yes } Function Main(): Int32 { Return 42; }", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Exceptions.{Try, Catch, Throw};
Import Syntax Robix.Language.DataTypes.{Enum};
Enum Failure { Broken }
Function Main(): Int32 {
    Try { Throw Failure.Broken; } Catch (failure: Failure) {
        If (failure == Failure.Broken) { Return 42; }
    }
    Return 0;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.DataTypes.{Enum};
Enum ByteState: UInt8 { Last = 255, Reset = 1, Following, Alias = 2 }
Enum Signed: Int8 { Below = -1, Zero }
Enum Large: UInt64 { Last = 18446744073709551615 }
Packed Struct Slot { Var state: ByteState; Offset 1; Var value: Int32; }
Function Main(): Int32 {
    Var slot = Slot(ByteState.Following, 42);
    If (slot.state != ByteState.Alias || Hash(slot.state) != Hash(ByteState.Alias)) { Return 1; }
    If (Hash(Signed.Zero) != UInt64(0) || Hash(Large.Last) != UInt64.Max) { Return 2; }
    If (SizeOf(ByteState) != USize(1) || OffsetOf(Slot, value) != USize(1)) { Return 3; }
    Return slot.value;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    for declaration in ("Enum Bad: Bool { First }", "Enum Bad: UInt8 { First = 255, Overflow }",
                        "Enum Bad { First, First }"):
        source.write_text(declaration + " Function Main(): Int32 { Return 0; }", encoding="ascii")
        for tool in compiler, interpreter:
            assert "[Enum001]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.DataTypes.{Enum};
Flags Enum Access: UInt8 { None = 0, Read = 1, Write = 2, Both = 3 }
Function Main(): Int32 {
    Mut Var mask = Access.Read;
    mask |= Access.Write;
    If (mask != Access.Both || (mask ^ Access.Read) != Access.Write) { Return 1; }
    If ((~Access.Read) != Access.Write || (mask & Access.None) != Access.None) { Return 2; }
    Return 42;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    for declaration in ("Flags Enum Bad: Int8 { A = 1 }", "Flags Enum Bad { A }",
                        "Flags Enum Bad { A = 1, Invalid = 3 }"):
        source.write_text(declaration + " Function Main(): Int32 => 0;", encoding="ascii")
        for tool in compiler, interpreter:
            assert "[Enum002]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.DataTypes.{Record};
Record Marker();
Function Read(value: Marker): Int32 => 42;
Function Main(): Int32 => Read(Marker());
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text("LanguageProfile Kernel; Record Marker();", encoding="ascii")
    for tool in compiler, interpreter:
        assert "[Syntax005]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text('''Record Coordinate(x: Int32, y: Int32);
Function Main(): Int32 {
    Var value = Coordinate(y: 23, x: 19);
    Var equivalent = Coordinate(19, 23);
    If (value != equivalent || Hash(value) != Hash(equivalent)) { Return 1; }
    If (value == Coordinate(20, 22)) { Return 2; }
    Return value.x + value.y;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    for declaration in ("Record Bad(x: Int32, x: Int32);", "Record Bad(x: Int32,);"):
        source.write_text(declaration + " Function Main(): Int32 => 0;", encoding="ascii")
        for tool in compiler, interpreter:
            assert "[Record001]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text("Record Item(value: Int32); Function Main(): Int32 { Var item = Item(); Return 0; }", encoding="ascii")
    for tool in compiler, interpreter:
        assert "[Call001]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.DataTypes.{Union};
Union Status { Pending; Finished(Int32); Failed(Int32); Flag(Bool); }
Struct Layout { Var tag: UInt32; Var value: Int32; Var flag: Bool; }
Function Ready(value: Status): Bool => value == Status.Finished(42);
Function Main(): Int32 {
    If (Ready(Status.Pending)) { Return 1; }
    If (Ready(Status.Finished(0))) { Return 2; }
    If (Hash(Status.Finished(42)) != Hash(Status.Finished(42))) { Return 3; }
    If (Ready(Status.Failed(42))) { Return 4; }
    If (SizeOf(Status) != SizeOf(Layout) || AlignOf(Status) != AlignOf(Layout)) { Return 5; }
    If (Ready(Status.Finished(42))) { Return 42; }
    Return 2;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Async.{Async, Await};
Async Function Read(value: Int32): Int32 {
    If (value == 41) { Return 42; }
    Return value;
}
Async Function Fetch(): Int32 => Await(Read(value: 41));
Async Function Flush(): Void {}
Function Main(): Int32 {
    Var flush: Task<Void> = Flush();
    Var task: Task<Int32> = Fetch();
    Await(flush);
    Return Await(task);
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    run(compiler, source, ir, "--Emit", "IR")
    task_ir = ir.read_text(encoding="ascii")
    assert "switch i8" in task_ir and re.search(r'\.\$resume"?\(ptr\b', task_ir)

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Async.{Async, Await, Channel, ChannelSend, ChannelReceive};
Async Function Send(output: Channel<Int32>, value: Int32): Bool => ChannelSend(output, value);
Async Function Receive(input: Channel<Int32>): Int32? => ChannelReceive(input);
Function Main(): Int32 {
    Var channel = Channel(2);
    Var first = Send(channel, 19);
    Var second = Send(channel, 11);
    If (!Await(first)) { Return 1; }
    If (!Await(second)) { Return 2; }
    If (Await(Send(channel, 201))) { Return 3; }
    Var a = Await(Receive(channel)) ?? 0;
    Var sent = Await(Send(channel, 12));
    If (!sent) { Return 4; }
    Var b = Await(Receive(channel)) ?? 0;
    Var c = Await(Receive(channel)) ?? 0;
    If (Await(Receive(channel)) != Null) { Return 5; }
    Return a + b + c;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)

    source.write_text('''Async Function Flush(): Void {}
Function Main(): Int32 {
    Var pending = Flush();
    If (True) { Return 42; }
    Return 0;
}
''', encoding="ascii")
    for tool in (compiler, interpreter):
        checked = run(tool, source, "--Verify", "--Json")
        warnings = [entry for entry in map(json.loads, checked.stderr.splitlines()) if entry["Code"] == "Async012"]
        assert len(warnings) == 1 and warnings[0]["Severity"] == "Warning"
    run(interpreter, source, status=42)

    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Async.{Mutex, Lock};
Import Syntax Robix.Language.Exceptions.{Try, Catch, Throw};
Import Syntax Robix.Language.DataTypes.{Enum};
Enum Flow { Exit }
Function Main(): Int32 {
    Var gate = Mutex();
    Mut Var count = 0;
    Try { Lock (gate) { Throw Flow.Exit; } } Catch (signal: Flow) {}
    While (True) {
        Lock (gate) {
            count += 20;
            If (count == 20) { Continue; }
            Break;
        }
    }
    Lock (gate) { Return count + 2; }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)

    source.write_text('''Async Function Read(owner: Owned<Int32>): Int32 {
    Return ReadCell(owner);
}
Async Function Unwanted(owner: Owned<Int32>): Void { Panic; }
Async Function Combine(first: Owned<Int32>, second: Owned<Int32>): Int32 {
    Var pending = Read(Move(first));
    Var prior = Await(pending);
    WriteCell(second, ReadCell(second) + prior);
    Return ReadCell(second);
}
Struct Message { Mut Var number: Int32; }
Async Function Snapshot(message: Message): Int32 => message.number;
Async Function Parent(): Int32 {
    TaskScope {
        Var owner = Own(0);
        Var sibling = Unwanted(Move(owner));
        Var answer = Own(42);
        Var child = Read(Move(answer));
        Return Await(child);
    }
}
Function Main(): Int32 {
    Mut Var count = 0;
    While (count < 40000) {
        Var discarded = Own(count);
        Var pending = Unwanted(Move(discarded));
        CancelTask(pending);
        count += 1;
    }
    Var owner = Own(42);
    Var loan = BorrowCell(owner);
    Var copied = ReadRef(loan);
    If (copied != 42) { Return 1; }
    While (count > 0) {
        Var discarded = Own(count);
        Var pending = Unwanted(Move(discarded));
        count -= 1;
        Continue;
    }
    Var task = Read(Move(owner));
    Mut Var message = Message(42);
    Var snapshot = Snapshot(message);
    message.number = 0;
    If (Await(Snapshot(Message(42))) != 42) { Return 1; }
    Var recorded = Await(snapshot);
    If (recorded != 42) { Return 1; }
    Var left = Own(19);
    Var right = Own(23);
    If (Await(Combine(Move(left), Move(right))) != 42) { Return 1; }
    If (Await(Parent()) != 42) { Return 1; }
    Return Await(task);
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)

    for text, code in (
        ("Union Bad {}", "Union001"),
        ("Union Bad { Ready; Ready; }", "Union001"),
        ("Union State { Empty; } Record State();", "Record001"),
        ("Union State { Empty; } Function Main(): Int32 { Var state = State.Missing; Return 0; }", "Union001"),
        ("Union State { Ready(Int32); } Function Main(): Int32 { Var state = State.Ready(True); Return 0; }", "Type001"),
        ("Union Bad { Data(Ptr); }", "Union002"),
        ("LanguageProfile Kernel; Union State { Empty; }", "Syntax005"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in compiler, interpreter:
            assert f"[{code}]" in run(tool, source, "--Verify", status=1).stderr
    source.write_text("Function Match(): Int32 { Return 42; } Function Main(): Int32 => Match();", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text('''LanguageProfile Kernel;
Import Syntax Robix.Language.Patterns.{Match};
Function Abort(): Int32 { Panic; }
Function Main(): Int32 {
    Var selected = Match (2) { Case 0..<2 => Abort(); Case 2..=3 => 42; Default => Abort(); };
    If (Match ('z') { Case 'a'..='z' => False; Default => True; }) { Return 1; }
    Match (selected) {
        Case 42 { Return selected; }
        Default { Return Abort(); }
    }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text('''Function Main(): Int32 {
    Let dynamic = False;
    dynamic = 42;
    Var present: Int32? = Some(42);
    Var answer = Match (dynamic) { Case Is Bool => 1; Case Is Int32 => AsType(dynamic, Int32); Default => 2; };
    Match (present) { Case Is Int32 { Return answer; } Default { Return 3; } }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text('''Union Answer { Missing; Found(Int32); }
Function Trap(): Bool { Panic; }
Function Main(): Int32 {
    Var input = Answer.Found(21);
    Var first = Match (input) {
        Case Missing Where (Trap()) => 0;
        Case Found(number) Where (number == 0) => 0;
        Case Found(number) Where (number > 0) => number;
        Default => 0;
    };
    Match (input) {
        Case Found(Ref(number)) Where (ReadRef(number) == 21) { Return first + ReadRef(number); }
        Case Found(number) { Return number; }
        Case Missing { Return 0; }
    }
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text('''Function Main(): Int32 {
    Var cell = Own(42);
    Var loan = BorrowCell(cell);
    Var result = Match (ReadRef(loan)) { Case 42 => 42; Default => 0; };
    Var moved = Move(cell);
    If (ReadCell(moved) == result) { Return result; }
    Return 0;
}
''', encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text('''Union Answer { Missing; Found(Int32); }
Function Main(): Int32 => Match (Answer.Found(42)) {
    Case Missing => 0;
    Case Found(number) => number;
};
''', encoding="ascii")
    ir = work / "Program.ll"
    run(compiler, source, ir, "--Emit", "IR")
    lowered = ir.read_text(encoding="ascii")
    assert "%union.Answer = type { i32, i32 }" in lowered
    assert re.search(r"br i1 %\w+, label %matchArm\d+, label %matchNext\d+", lowered)
    run(interpreter, source, status=42)
    package = work / "Packages" / "Acme" / "Math.rx"
    package.parent.mkdir(parents=True)
    package.write_text('''Package Acme.Math Version "1.0.0" Edition "1";
Extension Contract(NoAllocation, NoOwnership);
Operator Function Add(left: Int32, right: Int32): Int32 { Return left + right; }
Syntax Count = Type Int32;
Syntax Pair = Type Array<Int32, 2>;
Syntax Hidden = Modifier Private;
Syntax Writable = Modifier Mut;
Syntax Slot = Member Var;
Syntax Routine = Member Function;
Syntax Arm = Pattern Case;
Syntax Otherwise = Pattern Default;
Syntax Guard = Pattern Where;
Syntax Plus = Operator +;
Syntax Times = Operator *;
Syntax Starting = Literal 6;
Pattern Brackets = "[", "]";
Pattern Inputs = "(", Capture left: Int32, ",", Capture right: Bool, ")";
Pattern Named = "(", Capture field: Identifier, ")";
Pattern Suffixes = "[", Optional("Fast"), Repeat(",", "Ready"), "]";
Function Total(left: Int32, right: Bool): Int32 {
    If (right) { Return left; }
    Return 0;
}
Function Answer(): Int32 => 42;
Expand Selected = Inputs => Total;
Expand ExpandedAnswer = Suffixes => Answer;
Expand QuotedAnswer = Brackets => Quote { 40 + 2 };
Expand Reused = Inputs => Quote { Splice(left) + Splice(left) + 2 };
Expand Hygienic = Inputs => Quote { Var temporary = Splice(left); temporary + 1 };
Expand ReferTo = Named => Quote { Var amount = 2; Capture(field) + amount };
''', encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{Add}; Function Main(): Int32 => 40 Add 2;", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text("Import Syntax Acme.Math.{Count, Pair}; Function Read(value: Count): Count => value; "
                      "Function Main(): Int32 { Var pair: Pair = [40, 2]; Return Read(pair[0]) + pair[1]; }", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")
    original_package = package.read_text(encoding="ascii")
    package.write_text(original_package.replace('Pattern Brackets = "[", "]";', 'Pattern Brackets = "a b";'), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern001")
    package.write_text(original_package.replace("Capture right: Bool", "Capture left: Bool"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern002")
    package.write_text(original_package.replace('Capture right: Bool, ")"', "Capture right: Bool"), encoding="ascii")
    run(interpreter, source, "--Verify", status=1, message="Pattern002")
    package.write_text(original_package.replace('Optional("Fast"), Repeat(",", "Ready")',
                      'Optional("Fast"), "Fast"'), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern003")
    package.write_text(original_package.replace('Optional("Fast")', "Optional(Capture name: Identifier)"), encoding="ascii")
    run(interpreter, source, "--Verify", status=1, message="Pattern003")
    package.write_text(original_package, encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{Selected, ExpandedAnswer}; "
                      "Function Main(): Int32 => Selected(20, True) + ExpandedAnswer[Fast, Ready, Ready] - 20;", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")
    source.write_text(source.read_text().replace("Selected(20, True)", "Selected(20, 1)"), encoding="ascii")
    run(interpreter, source, "--Verify", status=1, message="Type001")
    package.write_text(original_package.replace("Inputs => Total", "Inputs => Answer"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern004")
    package.write_text(original_package, encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{QuotedAnswer}; Function Main(): Int32 => QuotedAnswer[];", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")
    package.write_text(original_package.replace("Quote { 40 + 2 }", "Quote { local }"), encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{QuotedAnswer}; "
                      "Function Main(): Int32 { Var local = 42; Return QuotedAnswer[]; }", encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Binding004")
    package.write_text(original_package, encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{Reused}; "
                      "Function Twenty(): Int32 => 20; Function Main(): Int32 => Reused(Twenty(), True);", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, ir, "--Emit", "IR")
    assert ir.read_text(encoding="ascii").count("call i32 @Robix.Twenty()") == 1
    package.write_text(original_package.replace("Splice(left)", "Splice(missing)"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern006")
    package.write_text(original_package, encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{Hygienic}; Function Main(): Int32 { "
                      "Var temporary = 21; Return Hygienic(10, True) + Hygienic(9, False) + temporary; }", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")
    package.write_text(original_package.replace("temporary + 1", "Var temporary = 2; temporary"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern007")
    package.write_text(original_package, encoding="ascii")
    source.write_text("Import Syntax Acme.Math.{ReferTo}; Function Main(): Int32 { "
                      "Mut Var amount = 40; Return ReferTo(amount); }", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")
    source.write_text(source.read_text().replace("ReferTo(amount)", "ReferTo(missing)"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern008")
    source.write_text("Import Syntax Acme.Math.{Hygienic, Reused}; Function Main(): Int32 => "
                      "Hygienic(Reused(10, True), False) + Hygienic(18, True);", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, native)
    run(native, status=42)
    source.write_text("Function Main(): Int32 { Var quote = Quote { 42 }; Return 0; }", encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Pattern009")
    source.write_text("Import Syntax Acme.Math.{Count, Pair}; Function Read(value: Count): Count => value; "
                      "Function Main(): Int32 { Var pair: Pair = [40, 2]; Return Read(pair[0]) + pair[1]; }", encoding="ascii")
    source.write_text(source.read_text().replace("Import Syntax Acme.Math.{Count, Pair};", "Import Acme.Math;"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Type001")
    source.write_text("Import Syntax Acme.Math.{Hidden, Slot, Routine}; "
                      "Class Item { Hidden Slot count: Int32; Routine Read(): Int32 { Return count; } } "
                      "Function Main(): Int32 => Item(42).Read();", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text(source.read_text().replace("Item(42).Read()", "Item(42).count"), encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Modifier004")
    source.write_text("Import Syntax Acme.Math.{Writable, Slot}; "
                      "Struct Item { Writable Mut Slot count: Int32; }", encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Modifier001")
    aliases = "Import Syntax Acme.Math.{Arm, Otherwise, Guard}; "
    source.write_text(aliases + "Function Main(): Int32 => Match (2) { Arm 2 Guard (True) => 42; Otherwise => 0; };", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text(aliases + "Function Main(): Int32 { Match (2) { Arm 2 { Return 42; } Otherwise { Return 0; } } }", encoding="ascii")
    run(interpreter, source, status=42)
    source.write_text(aliases + "Function Main(): Int32 => Match (2) { Arm 2 Guard (False) => 42; };", encoding="ascii")
    run(compiler, source, "--Verify", status=1, message="Match006")
    source.write_text("Import Syntax Acme.Math.{Plus, Times, Starting}; Const BASE = Starting; "
                      "Function Main(): Int32 => BASE Plus 3 Times 12;", encoding="ascii")
    run(interpreter, source, status=42)
    run(compiler, source, "--Verify")

    author = work / "Author"
    author.mkdir()
    header = 'Package Acme.Profiled Version "1.0.0" Edition "1";\n'
    (author / "Profiled.rx").write_text(header + 'LanguageProfile Standard;\nSource "Body.rx";\n', encoding="ascii")
    (author / "Body.rx").write_text(header + loop.replace("Function Main()", "Function Compute()"), encoding="ascii")
    manifest = author / "Profiled.rxp"
    manifest.write_text('Package Profiled { Entry = "Profiled.rx"; Version = "1.0.0"; }', encoding="ascii")
    published = work / "Published"
    run(*cli, "publish", manifest, "--Repository", published)
    source.write_text("Import Acme.Profiled; Function Main(): Int32 => Acme.Profiled.Compute();", encoding="ascii")
    run(interpreter, source, "--PackageRoot", published, status=42)
    source.write_text("LanguageProfile Kernel; Import Acme.Profiled; " + loop, encoding="ascii")
    run(interpreter, source, "--PackageRoot", published, "--Verify", status=1, message="Syntax005")

    for text, code in (
        ("LanguageProfile Kernel; Import Robix.Language; " + loop, "Syntax005"),
        ("Import Syntax Robix.Language.ControlFlow.{In}; " + loop, "Syntax005"),
        ('Import Syntax Robix.Language.ControlFlow Version "^2.0.0";', "Package004"),
        ("Import Syntax Robix.Language.Patterns.{For};", "Package013"),
        ("LanguageProfile Kernel; Enum Answer { Yes }", "Syntax005"),
        ("LanguageProfile Kernel; Function Main(): Int32 { Try { Return 0; } Catch (error: Int32) {} Return 1; }", "Syntax005"),
        ("LanguageProfile Kernel; Extern Function External(): Int32;", "Syntax005"),
        ("LanguageProfile Kernel; Import Syntax Robix.Language.Assembly; "
         'Function Main(): Int32 { Unsafe(Asm("nop", "", NoMemory, NoOwnership)); Return 0; }',
         "requires Permit Hardware"),
        ("LanguageProfile Kernel; Function Main(): Int32 { Match (1) {} Return 0; }", "Syntax005"),
        ("Import Syntax Robix.Language.Patterns.{Match}; Function Main(): Int32 { Match (1) {} Return 0; }", "Match006"),
        ("Function Main(): Int32 { Match (1) { Default {} Case 1 {} } Return 0; }", "Match002"),
        ("Function Main(): Int32 => Match (1) { Default => 1; Default => 2; };", "Match002"),
        ("Function Main(): Int32 => Match (True) { Case False..=True => 1; Default => 2; };", "Match003"),
        ("Function Main(): Int32 => Match (1) { Case 1 Where (1) => 1; Default => 2; };", "Type001"),
        ("Union Answer { Found(Int32); Missing; } Function Main(): Int32 { "
         "Var result = Match (Answer.Found(1)) { Case Found(number) => number; Default => number; }; Return 0; }", "Source001"),
        ("Union Answer { Found(Int32); } Function Main(): Int32 { "
         "Var number = 1; Match (Answer.Found(1)) { Case Found(number) {} Default {} } Return 0; }", "Match004"),
        ("Union Answer { Found(Int32); } Function Main(): Int32 { "
         "Match (Answer.Found(1)) { Case Found(number) { number = 2; } Default {} } Return 0; }", "Binding002"),
        ("Function Main(): Int32 { Var owner = Own(1); Var loan = BorrowCell(owner); "
         "Match (loan) { Default {} } Return 0; }", "Match001"),
        ("Function Take(owner: Owned<Int32>): Int32 { Return ReadCell(owner); } "
         "Function Main(): Int32 { Var owner = Own(1); Return Match (Take(Move(owner))) { Default => 42; }; }", "Call001"),
        ("Union Answer { Found(Int32); } Function Main(): Int32 => "
         "Match (Answer.Found(1)) { Case Found(Move(number)) => 1; Default => 0; };", "Match005"),
        ("Union Answer { Found(Int32); } Function Main(): Int32 { "
         "Var escaped = Match (Answer.Found(1)) { Case Found(Ref(number)) => number; Default => 0; }; Return 0; }", "Match001"),
        ("Function Main(): Int32 => Match (True) { Case True Where (True) => 42; Case False => 0; };", "Match006"),
        ("Function Main(): Int32 => Match (2) { Case 2 => 1; Case 2 => 2; Default => 0; };", "Match007"),
        ("Function Main(): Int32 => Match (2) { Case 3..<3 => 42; Default => 0; };", "Match007"),
        ("Function Main(): Int32 => Match (2) { Case Is Bool => 42; Default => 0; };", "Match007"),
        ("Function Main(): Int32 => Match (True) { Case True => 42; Case False => 0; Default => 1; };", "Match007"),
        ("LanguageProfile Kernel; Iterator Function Values(): Int32 { Yield 42; }", "Syntax005"),
        ("Iterator Function Values(): Int32 {}", "Iteration003"),
        ("Iterator Function Values(): Int32 { Yield False; }", "Type001"),
        ("Import Syntax Robix.Language.Async; Async Function Main(): Int32 { Return 0; }", "Async001"),
        ("LanguageProfile Kernel; Async Function Fetch(): Int32 => 42;", "Syntax005"),
        ("Async Function Fetch<Type>(): Int32 => 42;", "Async001"),
        ("Async Function Stop(): Never { Panic; }", "Async003"),
        ("Async Function Fetch(): Ptr { Panic; }", "Async003"),
        ("Enum Failure { Broken } Async Function Fetch(): Int32 Throws Failure { Return 42; }", "Async003"),
        ("Async Function Fetch(): Bool => True; Function Main(): Int32 => Await(Fetch());", "Type001"),
        ("Async Function Fetch(): Int32 { Return; }", "Async004"),
        ("Async Function Flush(): Void { Return 1; }", "Async004"),
        ("Async Function Fetch(): Int32 { If (True) { Return 42; } }", "Call002"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Var task: Task<Bool> = Fetch(); Return 0; }", "Async003"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Var task = Fetch(); "
         "Var first = Await(task); Return first + Await(task); }", "Async005"),
        ("Async Function Fetch(owner: Owned<Int32>): Int32 => ReadCell(owner); "
         "Function Main(): Int32 { Var owner = Own(42); Var task = Fetch(Move(owner)); Return ReadCell(owner); }", "Ownership001"),
        ("Async Function Fetch(reference: Ref<Int32>): Int32 => ReadRef(reference);", "Async006"),
        ("Async Function Fetch(address: Ptr): Int32 { Panic; }", "Async008"),
        ("Async Function Fetch(first: Owned<Int32>, second: Owned<Int32>): Int32 => 42; "
         "Function Main(): Int32 { Var owner = Own(42); Return Await(Fetch(Move(owner), Move(owner))); }", "Call001"),
        ("Struct Indirect { Var address: Ptr; } Async Function Fetch(value: Indirect): Int32 { Panic; }", "Async008"),
        ("Function ReadNative(): Int32 { Var data = Buffer(1); Return Unsafe(Load(Unsafe(BufferAddress(data)))); } "
         "Async Function Fetch(): Int32 => ReadNative(); Function Main(): Int32 => Await(Fetch());", "Async009"),
        ("Extern Function Foreign(): Int32; Async Function Fetch(): Int32 => Unsafe(Foreign()); "
         "Function Main(): Int32 => Await(Fetch());", "Async009"),
        ("Interface Source { Function Read(): Int32; } Struct Reader: Source { Function Read(): Int32 { Return 42; } } "
         "Function Inspect(value: Source): Int32 => value.Read(); Async Function Fetch(): Int32 => Inspect(Reader()); "
         "Function Main(): Int32 => Await(Fetch());", "Async009"),
        ("Async Function Fetch(): Int32 => 41; Function Main(): Int32 { Var owner = Own(1); Var loan = BorrowCell(owner); "
         "Var value = Await(Fetch()); Return value + ReadRef(loan); }", "Async006"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Var task = Fetch(); "
         "CancelTask(task); Return Await(task); }", "Async005"),
        ("Async Function Fetch(): Bool => True; Function Main(): Int32 { Var task = Fetch(); "
         "Var test = False && Await(task); CancelTask(task); Return 42; }", "Async005"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { "
         "TaskScope { Var child = Fetch(); } Return Await(child); }", "Async002"),
        ("Async Function Flush(): Void {} Function Main(): Int32 { Var task = Flush(); DetachTask(task); Return 0; }", "Async011"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Var task = Fetch(); Return DetachTask(task); }", "Async011"),
        ("LanguageProfile Kernel; Import Syntax Robix.Language.Async.{Async}; "
         "Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Var task = Fetch(); CancelTask(task); Return 0; }", "Syntax005"),
        ("LanguageProfile Kernel; Import Syntax Robix.Language.Async.{Mutex}; "
         "Function Main(): Int32 { Var gate = Mutex(); Lock (gate) {} Return 0; }", "Syntax005"),
        ("Function Main(): Int32 { Var gate = Mutex(); Lock (gate) { Lock (gate) {} } Return 0; }", "Lock002"),
        ("Async Function Fetch(): Void {} Function Main(): Int32 { "
         "Var gate = Mutex(); Lock (gate) { Await(Fetch()); } Return 0; }", "Lock002"),
        ("Async Function Fetch(): Int32 => 42; Function Read(): Int32 => Await(Fetch()); "
         "Function Proxy(): Int32 => Read(); Function Main(): Int32 { "
         "Var gate = Mutex(); Lock (gate) { Return Proxy(); } }", "Lock003"),
        ("Async Var answer = 42;", "expected"),
        ("Function Sync(): Int32 => 42; Function Main(): Int32 => Await(Sync());", "Async002"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 => Fetch();", "Async002"),
        ("Async Function Fetch(): Int32 => 42; Function Main(): Int32 { Await(Fetch()); Return 0; }", "Async002"),
        ("LanguageProfile Kernel; Import Syntax Robix.Language.Async.{Async}; "
         "Async Function Fetch(): Int32 => 42; Function Main(): Int32 => Await(Fetch());", "Syntax005"),
        ("LanguageProfile Kernel; Function Main(): Int32 { Var items = [1, 2]; Return 0; }", "Syntax005"),
        ("LanguageProfile Unknown;", "Syntax007"),
        ("Const BASE = 0; LanguageProfile Kernel;", "Package010"),
    ):
        source.write_text(text, encoding="ascii")
        for tool in (compiler, interpreter):
            run(tool, source, "--Verify", status=1, message=code)


if __name__ == "__main__":
    verify(*(Path(arg) for arg in sys.argv[1:]))
    print("Section 2.07 syntax registry, activation, and version checks passed")
