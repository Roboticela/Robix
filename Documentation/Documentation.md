# Robix Documentation Plan

This file is the plan for the Robix book. It is not a lesson yet. We write the lessons one by one, in the order of the checklist below. A lesson stays unchecked until its page is written and its sample program runs.

The reader is a student in class 6, about 11 or 12 years old, who has not programmed before. The same book then grows, in the same words, until the last chapters are complete applications: tested, explained, packaged, and compiled with `Robixc`.

The book is complete only when every box in this file and in the index files is checked. Those indexes were taken from the compiler sources in this folder.

- **Syntax.** Every token in `TokenKind`, and every form the parser builds. The boxes are `10Syntax/Tokens.md` and `10Syntax/Forms.md`.
- **Packages.** Every `Function`, `Constructor`, `Destructor`, and `Operator` under `Packages`, public and private. The boxes are `11Packages/Index.md`. There are 3,368. 2,845 of them are public.
- **The rest of the source.** Every function outside `Packages` is in `13Compiler/Index.md`. There are 1,378. Test files are not in either function index. A `Test` is a form in `10Syntax/Forms.md`.
- **Messages.** Every `RX###` code in the sources is in `12Messages/Index.md`. There are 60. No `RXU###` code is in this folder.
- **Files.** Every file kind, project word, 3D word, and UI word that this folder actually contains is in `14Files/Index.md`.
- **Tools.** Every `Robix` command, every `Robixc` command, every flag, every target, every exit code, and every build file name is in `15Tools/Index.md`.

## How a reader moves through the book

1. Read one short page.
2. Type the program.
3. Run it.
4. Change one thing and run it again.
5. Open the next page only after the current program works.

Each page teaches one new idea. Earlier pages stay true. Later pages do not ask the reader to forget a simple word and learn a harder word for the same thing.

## Rule list

These rules apply to every file we add under `Documentation`.

1. Write for a class 6 student. Short sentences. Everyday words. One idea at a time.
2. If a hard word is required, define it in the same paragraph, in plain language. Example: "A function is a named recipe the computer can run again."
3. Show a working program before a definition list. The reader sees the program do something, then learns the names of the parts.
4. Every code sample is real Robix. It uses the keywords the compiler accepts, written in PascalCase, such as `Function`, `If`, `Return`, and `String`.
5. Do not invent syntax, commands, packages, or file names. If the compiler or the tools do not do it yet, the page says so in one sentence and does not pretend.
6. Every sample that is a program can be saved as a `.rx` file and run with `Robix`. Every sample that is a test can be run with `Robix Test`.
7. Explain the `Exit` line the tools print. `Exit 0` means the program finished well. A higher number means something went wrong.
8. Use PascalCase for documentation file names and for Robix keywords. `Hello.md`, not `hello.md`. `BuildReport.txt`, not `build-report.txt`.
9. Programmer names follow the language convention: variables and parameters use camelCase, functions, types, and classes use PascalCase, and constants use UPPER_SNAKE_CASE.
10. Keywords are PascalCase. The book never shows `function` or `if` as the spelling to type. If a wrong spelling is useful as a warning, the page shows the warning and the correct spelling beside it.
11. One new idea per section. A page may use old ideas. It introduces only the idea in its title.
12. Say what the reader types, what the computer prints, and what that printout means.
13. Put the smallest program first. Put the grown program second. Do not open a chapter with the finished application.
14. A production chapter still uses class 6 words. "Production" means the program is complete: it has a package, an `Explain` block, tests, a clear `Exit` code, and a build under `Build`. It does not mean the sentences get harder.
15. Every function in a lesson that is meant to be compiled has an `Explain` block once the `Explain` page has been read. Pages before that page may omit it and say why.
16. Tests live in a companion file such as `Hello.test.rx`. The book says that a `.test.rx` or `.tests.rx` file is for checking functions. `Robixc` does not compile a test file.
17. Generated files stay inside `Build`. Lessons never tell the reader to create `BuildInfo`, `input.hash`, a `Libraries` folder, or a `.robix` folder in the source folder.
18. Cache files in examples use the real names: `Build/Cache/CompileStats.txt`, `Build/Cache/TestsCache.txt`, `Build/Cache/BuildReport.txt`, and the PascalCase `Hash.txt`, `Tests.txt`, `Link.txt`, `Record.txt`, and `Symbols.txt` records.
19. Windows and Linux are both shown when the result differs. On this book's Windows pages the program is `Name.exe` inside `Build/Name/WindowsX64`. On Linux it is `Name` inside `Build/Name/LinuxX64`.
20. A page ends with three short tries: change a word, change a number, and predict the printout before running.
21. A page lists "What can go wrong" with the real message and the fix in one or two sentences.
22. Do not copy large copyrighted text into a lesson. Describe an idea and show a small original Robix program.
23. Do not teach a crime, a weapon, or a way to break into a computer. Production apps are ordinary useful programs: a quiz, a shop list, notes, a unit converter, a command tool.
24. Keep each lesson file able to stand alone after the pages it lists under "Read this first."
25. Mark the checklist item done only after the page exists and its main sample has been run.
26. The syntax book explains a form by showing the smallest program that uses it, then naming each piece. It does not open with a grammar diagram.
27. A syntax page covers one form. `If` and `Else` may share a page only when the second form is the other half of the first.
28. Every `Function`, `Constructor`, `Destructor`, and `Operator` is its own section, in source order, including `Private`, `Protected`, and `Internal`. The section has: a one-sentence meaning, the full signature, the Explain fields in easy words, one example, what it returns, and what goes wrong. If the source has no Explain block, the section says so.
29. Do not skip a declaration because it looks advanced or because it is private. Say what it does in a class 6 sentence, then show the example. If the example cannot run yet, the box stays open and the section says what is missing.
30. Package declarations are listed in `11Packages/Index.md`. Declarations in every other `.rx` file, except `.test.rx` and `.tests.rx`, are listed in `13Compiler/Index.md`.
31. One package is one file: `11Packages/Robix.Core.md`. Check a declaration's box only when that declaration's section and example are in the package file.
32. Every token in `10Syntax/Tokens.md` gets a section with one example, or one sentence that the reader never types that token.
33. Every form in `10Syntax/Forms.md` gets a section. A grouped lesson is not checked until the boxes it covers in `Tokens.md` and `Forms.md` are checked.
34. Every `RX###` code in `12Messages/Index.md` gets a section with the real message. Do not invent an `RXU` sentence. The message index says when those codes are absent.
35. Every command, flag, target, exit code, and build name in `15Tools/Index.md` gets a section.
36. Every file kind and every project, UI, and 3D word in `14Files/Index.md` gets a section. If this folder has no parser for that file, the page says so and does not invent a sample.

## What every lesson file contains

Use these headings, in this order, so every page feels familiar.

1. **Read this first.** The earlier pages this one needs. The first page says "None."
2. **Today's idea.** One sentence.
3. **The program.** The full sample.
4. **What each line does.** Line by line, in order.
5. **Run it.** The exact command and the printout, including the `Exit` line.
6. **Try this.** Three small changes.
7. **What can go wrong.** Two or three real mistakes.
8. **Words from this page.** The new words, each with a one-line meaning.
9. **Next.** The name of the next file.

A production chapter adds two headings after "The program."

- **The small version.** The same app with only what the reader already knows.
- **The finished version.** Package, `Explain`, tests, `Exit` codes, and `Robixc` output under `Build`.

## File names and folders

```
Documentation/Documentation.md          this plan
Documentation/01Start/                  first day
Documentation/02WordsAndNumbers/        values you can store
Documentation/03Choices/                decisions and repetition
Documentation/04Functions/              recipes, tests, and Exit
Documentation/05Collections/            lists and text
Documentation/06YourOwnTypes/           classes and the kinds you invent
Documentation/07Projects/               packages, projects, and Robixc
Documentation/08Applications/           complete programs
Documentation/09Reference/              lookup pages, still in plain words
Documentation/10Syntax/                 every way to write Robix
Documentation/10Syntax/Tokens.md        one checkbox per token
Documentation/10Syntax/Forms.md         one checkbox per form
Documentation/11Packages/               every current package and declaration
Documentation/11Packages/Index.md       one checkbox per package declaration
Documentation/12Messages/Index.md       one checkbox per RX code
Documentation/13Compiler/Index.md       one checkbox per declaration outside Packages
Documentation/14Files/Index.md          file kinds and the words those files use
Documentation/15Tools/Index.md          commands, flags, targets, exit codes, build names
```

Sample programs that belong to a lesson live next to that lesson, in a `Samples` folder inside the same book folder. A sample is a real `.rx` file, not a picture of code only. Example: `Documentation/01Start/Samples/Hello.rx`.

## Checklist

### 01 Start

The reader can install nothing new if `Robix` is already on the computer. They can print one line and read the `Exit` line.

- [x] `01Start/Welcome.md` — What Robix is, in one page, with no code.
- [x] `01Start/Install.md` — Find `Robix` and `Robixc` on Windows and on Linux. Add `Bin` to `PATH` only if the commands are not found.
- [ ] `01Start/Hello.md` — A program that prints `Hello`.
- [ ] `01Start/Run.md` — `Robix Hello.rx`. Read `Exit 0` and the success line.
- [ ] `01Start/Comments.md` — `//` notes and `/* */` notes. The computer skips them.
- [ ] `01Start/Names.md` — PascalCase keywords, camelCase variables and parameters, PascalCase functions/types/classes, and UPPER_SNAKE_CASE constants.

### 02 Words and numbers

The reader can store a number, a sentence, and a yes-or-no value, then print them.

- [ ] `02WordsAndNumbers/Numbers.md` — Whole numbers and `Int`.
- [ ] `02WordsAndNumbers/Words.md` — Text in quotes and `String`.
- [ ] `02WordsAndNumbers/Variables.md` — `Var`, `Let`, and `Const`. What may change, and what may not.
- [ ] `02WordsAndNumbers/Math.md` — Add, subtract, multiply, and divide. Show what happens with whole-number division.
- [ ] `02WordsAndNumbers/TrueAndFalse.md` — `Bool`, `True`, `False`, `And`, `Or`, and `Not`.
- [ ] `02WordsAndNumbers/Ask.md` — Read one line the person types.

### 03 Choices

The reader can make the program pick a path and repeat work.

- [ ] `03Choices/If.md` — Do something only when a test is true.
- [ ] `03Choices/Else.md` — The other path.
- [ ] `03Choices/Compare.md` — Equal, greater, and less. `Is` when the page needs it.
- [ ] `03Choices/While.md` — Repeat while a test stays true. Show a loop that is easy to stop.
- [ ] `03Choices/For.md` — `For index In 1..=5` and what the range means.
- [ ] `03Choices/StopEarly.md` — `Break` and `Continue`, each with one tiny loop.

### 04 Functions

The reader can name a recipe, give it inputs, get a result back, explain it, and test it.

- [ ] `04Functions/Functions.md` — `Function` with no inputs, called by name.
- [ ] `04Functions/Inputs.md` — Parameters. A function that adds two numbers.
- [ ] `04Functions/Return.md` — `-> Int`, `-> String`, `-> Bool`, and `Return`.
- [ ] `04Functions/Explain.md` — `Description`, `Input`, `Processing`, and `Output` in plain sentences.
- [ ] `04Functions/Tests.md` — A `.test.rx` file, `Robix Test`, and `Tests skipped` when nothing changed.
- [ ] `04Functions/Main.md` — `Main`, `ExitCode.Success`, and why `Robixc` will not compile a test file.

### 05 Collections

The reader can keep many values and walk through them.

- [ ] `05Collections/Lists.md` — Make a list, add an item, and read one item.
- [ ] `05Collections/Walk.md` — `For item In list`.
- [ ] `05Collections/Text.md` — Length, joining text, and reading one character, using the real `String` operations.
- [ ] `05Collections/Maps.md` — A name that finds a value, if `Map` is the tool the page uses. Confirm the sample runs before the page claims it.

### 06 Your own types

The reader can group data and give that group a name.

- [ ] `06YourOwnTypes/Classes.md` — A `Class` with fields and one function. `This` means the object you are inside.
- [ ] `06YourOwnTypes/Constructors.md` — How a new object starts.
- [ ] `06YourOwnTypes/Structs.md` — A small value group, and how it differs from a class in one paragraph plus one sample.
- [ ] `06YourOwnTypes/Enums.md` — A fixed set of names, with `ExitCode` as the familiar example.
- [ ] `06YourOwnTypes/Interfaces.md` — A promise of functions. One small type that keeps the promise.

### 07 Projects

The reader can split a program into files, test them, and compile them into a folder under `Build`.

- [ ] `07Projects/Packages.md` — `Package` and `Import Robix.Core`.
- [x] `07Projects/ProjectFile.md` — The supported `.rxp` project structure, targets, executable outputs, tasks, and current limits.
- [ ] `07Projects/Robix.md` — Run and test. What `Robix` writes under `Build/Cache`, including `TestsCache.txt` and `Config.txt`.
- [ ] `07Projects/Robixc.md` — `Robixc Name.rx` and `Robixc Compile Name.rx`. The output folder `Build/Name/WindowsX64` or `Build/Name/LinuxX64`. The `.exe` on Windows. The program file with no extension on Linux. Imported units as `.dll` or `.o`. `Tests skipped` and compile `Skipped` when a file did not change.
- [ ] `07Projects/BuildFolder.md` — What may appear in `Build` and what must not appear beside the source. PascalCase cache names.
- [ ] `07Projects/Problems.md` — A compiler warning, a compiler error, `Try` and `Catch` at the size of one sample, and `Exit` numbers other than 0.

### 08 Applications

Each application is two programs: a small one a class 6 student can read in one sitting, then the same idea finished as a production program. The finished program has a package, `Explain` on every function, tests, a project file where a project is needed, and a `Robixc` build.

- [ ] `08Applications/Greeting.md` — Print a greeting that uses the person's name. Finished: tested `Greet` function and a native build.
- [ ] `08Applications/Quiz.md` — Three questions, a score, and a final sentence. Finished: questions in a list, tests for the score, `Exit` codes for a bad run.
- [ ] `08Applications/Shop.md` — A few items, a cart, and a total. Finished: a `Class` for an item, tests for the total, no money left as a silent wrong type.
- [ ] `08Applications/Notes.md` — Write a note and read it back with the file tools the language already has. Finished: a package, tests that use a file under `Build`, and a clear message when the file is missing.
- [ ] `08Applications/Converter.md` — Convert one unit to another, such as minutes to seconds. Finished: a small library other programs can `Import`, with tests, compiled beside the program as `.dll` or `.o` when the assembler can encode it.
- [ ] `08Applications/Commands.md` — A tool with a few commands, such as `add` and `list`. Finished: `Main` reads the arguments, unknown commands return a non-zero `Exit`, and tests cover each command.
- [ ] `08Applications/Native.md` — Take the greeting application and compile it only with `Robixc`. Show the folder `Build/Greeting/WindowsX64` or the Linux folder, the executable, the skipped test line on the second run, and the skipped compile line when the source did not change.

### 09 Reference

These pages are lists. Each entry is still one or two plain sentences plus a tiny sample. They are written last, after the lessons have settled the words.

- [ ] `09Reference/Keywords.md` — Every keyword the lexer accepts, in PascalCase, with a one-line meaning. Keywords not taught earlier are marked "later" instead of being taught in full on this page.
- [ ] `09Reference/Types.md` — `Int`, `String`, `Bool`, `Float`, `Char`, and the other type names the language treats as keywords.
- [ ] `09Reference/Commands.md` — `Robix` and `Robixc` commands a reader has met, with one sample line each.
- [ ] `09Reference/BuildNames.md` — The `Build` folder and the PascalCase cache file names.
- [ ] `09Reference/WordList.md` — The "Words from this page" lines from the whole book, in alphabetical order.

### 10 Syntax

This is the complete syntax book. A new reader still starts at `01Start`. This book is the place that explains every form, in easy words, with one example each. The early lessons may be shorter than these pages. These pages are the full explanation.

- [ ] `10Syntax/Program.md` — A file, `Package`, and `Import`. The file kinds `.rx`, `.rxp`, `.rxu`, `.rx3d`, `.test.rx`, and `.tests.rx`.
- [ ] `10Syntax/Comments.md` — `//` and `/* */`.
- [ ] `10Syntax/Names.md` — Keywords in PascalCase, and names you invent.
- [ ] `10Syntax/Numbers.md` — Whole numbers, decimals, and the `0x`, `0b`, and `0o` forms.
- [ ] `10Syntax/Text.md` — `"..."`, character quotes, raw text, and `$"..."` text that inserts a value.
- [ ] `10Syntax/Variables.md` — `Let`, `Var`, and `Const`.
- [ ] `10Syntax/Types.md` — `Int`, `UInt`, `Float`, `Double`, `Decimal`, `Bool`, `Char`, `String`, `Void`, `Any`, `Dynamic`, `True`, `False`, and `Null`.
- [ ] `10Syntax/Operators.md` — `+`, `-`, `*`, `/`, and the other operator signs the language accepts. One sign, one example.
- [ ] `10Syntax/Compare.md` — `And`, `Or`, `Not`, `Equal`, and `Is`.
- [ ] `10Syntax/If.md` — `If` and `Else`.
- [ ] `10Syntax/Match.md` — `Match` and choosing one arm.
- [ ] `10Syntax/Loops.md` — `For`, `In`, ranges such as `1..=5`, `While`, `Do`, `Repeat`, `Loop`, `Break`, and `Continue`.
- [ ] `10Syntax/Functions.md` — `Function`, parameters, `Params`, `Return`, and `->`.
- [ ] `10Syntax/Explain.md` — `Description`, `Input`, `Processing`, and `Output`.
- [ ] `10Syntax/Tests.md` — `Test`, cases, and `Output`.
- [ ] `10Syntax/Visibility.md` — `Public`, `Private`, `Protected`, and `Internal`.
- [ ] `10Syntax/Classes.md` — `Class`, `Constructor`, `Destructor`, `This`, `Base`, `Static`, `Partial`, `Abstract`, `Override`, `Virtual`, `Sealed`, and `Final`.
- [ ] `10Syntax/MoreTypes.md` — `Struct`, `Enum`, `Interface`, `Trait`, `Implement`, `Implements`, `Service`, and `Connect`.
- [ ] `10Syntax/Generics.md` — `List<String>` and `Where`.
- [ ] `10Syntax/Async.md` — `Async`, `Await`, `Iterator`, and `Yield`.
- [ ] `10Syntax/Errors.md` — `Try`, `Catch`, `Finally`, `Throw`, `Defer`, and `Using`.
- [ ] `10Syntax/References.md` — `Ref`, `Out`, and `Mut`.
- [ ] `10Syntax/Extra.md` — The words that did not get their own early lesson. This page is not a lump. Each word is already a box in `Tokens.md` or `Forms.md`, and this page is checked only when those boxes are checked.
- [ ] `10Syntax/Tokens.md` — All 152 tokens from `TokenKind`, in source order.
- [ ] `10Syntax/Forms.md` — Every `AstKind`, every sign, every number suffix, every text escape, every pattern, every test check, every modifier, and every type shape.

### 11 Packages

There are 68 packages under `Packages` and 3,368 declarations in `11Packages/Index.md`. 2,845 are public. The rest are private. Each package becomes one easy page. Each declaration on that page is its own section, in source order. Constructors and destructors are included. Test files are not.

A declaration section always has these parts. For a constructor, destructor, or operator, use that keyword in place of `Function`.

1. **Meaning.** One sentence a class 6 student can read aloud.
2. **Signature.** The declaration line, unchanged. It may be `Public`, `Private`, `Protected`, or `Internal`.
3. **Belongs to.** The class, struct, or interface name.
4. **Explain.** `Description`, `Input`, `Processing`, and `Output`, rewritten in easy words. Keep the real meaning.
5. **Example.** A few lines that call the function. The example must be real Robix.
6. **Returns.** What the caller gets back.
7. **Trouble.** What `Fault` or a bad input does, when the source says so.

The package page starts with the package's own `Explain` description, the `Import` line, and the names of its types. Then the declarations, one by one.

The master list is `11Packages/Index.md`. Write `Robix.Core` first. Then the other packages in the order of that index. The count is every declaration, and the public count is in parentheses.

- [ ] `11Packages/Robix.Core.md` — 168 (159 public)
- [ ] `11Packages/Robix.Algorithms.md` — 75 (58 public)
- [ ] `11Packages/Robix.Algorithms.Graphs.md` — 129 (92 public)
- [ ] `11Packages/Robix.Algorithms.PatternMatching.md` — 55 (34 public)
- [ ] `11Packages/Robix.Algorithms.Searching.md` — 68 (55 public)
- [ ] `11Packages/Robix.Algorithms.Selection.md` — 55 (37 public)
- [ ] `11Packages/Robix.Algorithms.Sorting.md` — 103 (77 public)
- [ ] `11Packages/Robix.Algorithms.Strings.md` — 80 (52 public)
- [ ] `11Packages/Robix.Algorithms.Trees.md` — 86 (69 public)
- [ ] `11Packages/Robix.Async.md` — 26 (25 public)
- [ ] `11Packages/Robix.Attributes.md` — 23 (19 public)
- [ ] `11Packages/Robix.BigNumbers.md` — 48 (44 public)
- [ ] `11Packages/Robix.Cancellation.md` — 31 (27 public)
- [ ] `11Packages/Robix.Collections.md` — 104 (95 public)
- [ ] `11Packages/Robix.Color.md` — 36 (28 public)
- [ ] `11Packages/Robix.Concurrency.md` — 55 (54 public)
- [ ] `11Packages/Robix.Console.md` — 28 (17 public)
- [ ] `11Packages/Robix.Console.Application.md` — 8 (8 public)
- [ ] `11Packages/Robix.Console.Input.md` — 15 (14 public)
- [ ] `11Packages/Robix.Console.Screen.md` — 21 (20 public)
- [ ] `11Packages/Robix.Console.Widget.md` — 19 (16 public)
- [ ] `11Packages/Robix.Conventions.md` — 35 (28 public)
- [ ] `11Packages/Robix.Conversions.md` — 81 (71 public)
- [ ] `11Packages/Robix.Decimal.md` — 57 (55 public)
- [ ] `11Packages/Robix.Delegates.md` — 28 (22 public)
- [ ] `11Packages/Robix.Diagnostics.md` — 37 (27 public)
- [ ] `11Packages/Robix.Events.md` — 43 (35 public)
- [ ] `11Packages/Robix.Exceptions.md` — 23 (22 public)
- [ ] `11Packages/Robix.Functions.md` — 36 (31 public)
- [ ] `11Packages/Robix.Generics.md` — 25 (20 public)
- [ ] `11Packages/Robix.Gradient.md` — 13 (10 public)
- [ ] `11Packages/Robix.Host.md` — 9 (8 public)
- [ ] `11Packages/Robix.Interfaces.md` — 33 (31 public)
- [ ] `11Packages/Robix.Iteration.md` — 28 (27 public)
- [ ] `11Packages/Robix.Library.md` — 5 (5 public)
- [ ] `11Packages/Robix.Logging.md` — 8 (7 public)
- [ ] `11Packages/Robix.Math.md` — 88 (85 public)
- [ ] `11Packages/Robix.Math.Algebra.md` — 54 (39 public)
- [ ] `11Packages/Robix.Math.Arithmetic.md` — 71 (63 public)
- [ ] `11Packages/Robix.Math.Calculus.md` — 59 (57 public)
- [ ] `11Packages/Robix.Math.Geometry.md` — 76 (70 public)
- [ ] `11Packages/Robix.Math.LinearAlgebra.md` — 118 (104 public)
- [ ] `11Packages/Robix.Math.Numerical.md` — 69 (65 public)
- [ ] `11Packages/Robix.Math.Optimization.md` — 93 (79 public)
- [ ] `11Packages/Robix.Math.Probability.md` — 76 (65 public)
- [ ] `11Packages/Robix.Math.Random.md` — 55 (53 public)
- [ ] `11Packages/Robix.Math.SignalProcessing.md` — 139 (113 public)
- [ ] `11Packages/Robix.Math.Statistics.md` — 97 (74 public)
- [ ] `11Packages/Robix.Math.Trigonometry.md` — 63 (48 public)
- [ ] `11Packages/Robix.Memory.md` — 48 (31 public)
- [ ] `11Packages/Robix.Metadata.md` — 37 (24 public)
- [ ] `11Packages/Robix.Numerics.md` — 51 (50 public)
- [ ] `11Packages/Robix.Reflection.md` — 37 (32 public)
- [ ] `11Packages/Robix.Results.md` — 42 (41 public)
- [ ] `11Packages/Robix.Runtime.md` — 34 (27 public)
- [ ] `11Packages/Robix.Scheduling.md` — 49 (37 public)
- [ ] `11Packages/Robix.Services.md` — 38 (35 public)
- [ ] `11Packages/Robix.Symbols.md` — 10 (10 public)
- [ ] `11Packages/Robix.Synchronization.md` — 44 (43 public)
- [ ] `11Packages/Robix.Tasks.md` — 40 (37 public)
- [ ] `11Packages/Robix.Text.md` — 12 (11 public)
- [ ] `11Packages/Robix.Theme.md` — 7 (7 public)
- [ ] `11Packages/Robix.Threading.md` — 35 (34 public)
- [ ] `11Packages/Robix.Timers.md` — 38 (33 public)
- [ ] `11Packages/Robix.Types.md` — 39 (31 public)
- [ ] `11Packages/Robix.Units.md` — 55 (48 public)

### Function index

- [ ] `11Packages/Index.md` — 3,368 open boxes. This file is the list we write against. It is already created. Its boxes start open.

### 12 Messages

- [ ] `12Messages/Index.md` — 60 `RX` codes, each with the first sentence stored beside it. The `RXU` section is a note: those codes are not in this folder.

### 13 Compiler and other source

- [ ] `13Compiler/Index.md` — 1,378 declarations in `.rx` files outside `Packages`. A file with no declaration still has one box that names the file.

### 14 Files

- [ ] `14Files/Index.md` — `.rx`, `.test.rx`, `.tests.rx`, `.rxp`, `.rxu`, `.rx3d`, `.rxasm`, and `.robixignore`. Every project word, every 3D word from the editor grammar, and every UI word from the editor grammar. `.rx3d` has no compiler parser in this folder. `.rxu` has no `UI/*.rx` parser in this folder. The pages say that.

### 15 Tools

- [ ] `15Tools/Index.md` — 40 `Robix` commands, 38 `Robix` flags, every `Robixc` command and path form, 23 `Robixc` flags, four targets, five exit names, and the `Build` file names.

## Order of writing

Write in checklist order. Do not start `02WordsAndNumbers` until `01Start` is checked. Inside a book, write from the top of that book's list to the bottom.

For each file:

1. Write the page with the headings in "What every lesson file contains."
2. Save the sample next to it under `Samples`.
3. Run the sample with `Robix` or `Robix Test`.
4. If the sample fails, fix the page so it matches the language. Do not weaken a real error message to make the page look smooth.
5. Check the box in this file.

`08Applications` repeats the small-then-finished shape. The small version may only use ideas from books 01 through 04. The finished version may use books 05 through 07.

`10Syntax` starts after `04Functions`, so the reader already knows what a function is. Write those pages from top to bottom. Check a page only after its boxes in `10Syntax/Tokens.md` and `10Syntax/Forms.md` are checked.

`11Packages` starts after `07Projects`. Write `Robix.Core` first. Inside a package, write from the top of `11Packages/Index.md` to the bottom, private declarations included. Finish one declaration before the next.

`12Messages`, `13Compiler`, `14Files`, and `15Tools` come after `11Packages`. Write each index from top to bottom.

## What this book will not do

- It will not start with classes, generics, or the compiler's own source.
- It will not ask the reader to edit `Bootstrap` or C++ to learn Robix.
- It will not document a feature by wishing. A page that needs a feature the tools do not run yet waits, and the checklist item stays open with a one-line note of what is missing. `.rx3d` and `.rxu` stay inside that rule: the pages teach only the words present in this folder.
- It will not use a different spelling for `Exit`, `Function`, `String`, or any other keyword.

## Done when

The book is done when every box in this file is checked, every box in `10Syntax/Tokens.md`, `10Syntax/Forms.md`, `11Packages/Index.md`, `12Messages/Index.md`, `13Compiler/Index.md`, `14Files/Index.md`, and `15Tools/Index.md` is checked, and every sample under `Documentation` runs. A new reader can go from `Welcome.md` to `Native.md` without a page that assumes a hidden lesson. A reader who wants a token, a form, a function, a message, a file kind, or a command can open that index and find it by name.
