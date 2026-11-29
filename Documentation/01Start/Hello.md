# Your First Robix Program

**CHAPTER 01 — GETTING STARTED**

## Read this first

- [Welcome](./Welcome.md)
- [Installation](./Install.md)

## Overview

A Robix program is written in a source file with the `.rx` extension. The smallest useful program names a package, imports the core library, defines `Main`, prints text, and returns zero.

## Definition

`Package` gives the source file a name. `Import` adds another package to the program. `Function` declares a named operation. `Main` is the operation that starts the program.

`Print` writes text to the console. `Return ExitCode.Success` reports that the program finished successfully.

## Syntax

```robix
Package <PackageName>;

Import <PackageName>;

Public Function Main() -> ExitCode {
    Print(<text>);
    Return ExitCode.Success;
}
```

## Components

| Component | Meaning |
| --- | --- |
| `Package Robotics.Hello` | Names this source module |
| `Import Robix.Core` | Adds the standard core package |
| `Public` | Makes `Main` available to the program entry |
| `Function Main` | Names the program entry operation |
| `-> ExitCode` | Says that `Main` returns an exit status |
| `Print("Hello")` | Prints `Hello` |
| `Return ExitCode.Success` | Returns a successful exit code |
| `ExitCode.Success` | Represents successful completion |

## Code example

Save this program as `Hello.rx`:

```robix
Package Robotics.Hello;

Import Robix.Core;

Public Function Main() -> ExitCode {
    Print("Hello");
    Return ExitCode.Success;
}
```

## Output

Running the program should print:

```text
Hello
```

It should finish with:

```text
Exit 0
```

`Exit 0` means successful completion. A nonzero exit code means that the program or tool encountered a problem.

## Explanation

1. `Package Robotics.Hello;` declares the module name.
2. `Import Robix.Core;` makes core values and operations available.
3. `Public Function Main() -> ExitCode` declares the program entry and its exit status type.
4. `Print("Hello");` sends text to the console.
5. `Return ExitCode.Success;` finishes `Main` successfully.
6. The interpreter or compiler starts from `Main`.

## Run the program

From the folder that contains `Hello.rx`, run:

```text
Robix Hello.rx
```

On Windows, use:

```text
Robix.exe Hello.rx
```

`Robix` is the interpreter. It reads and runs the source file directly.

## Important notes

- PascalCase keywords begin with a capital letter.
- A string begins and ends with double quotes.
- A statement usually ends with `;`.
- `Main` is the program entry point.
- The package name is a choice made by the author.
- If the file is named `Hello.txt`, rename it to `Hello.rx`.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| `Robix` is not found | The tool is not in `PATH` | Use the full path to `Bin/Robix`, or add `Bin` to `PATH` |
| File not found | `Hello.rx` is not in the current folder | Save the file beside the terminal folder or pass the correct path |
| Wrong keyword spelling | Robix keywords use PascalCase | Type `Function`, `Print`, and `Return` with these spellings |
| Missing semicolon | A Robix statement is incomplete | Add `;` after statements |
| Missing package import | A core operation is unavailable | Add `Import Robix.Core;` |

## Try this

1. Change `Hello` to `Welcome`.
2. Change `ExitCode.Success` to `ExitCode.WarningExecution` and observe a warning exit.
3. Remove `Import Robix.Core;` only to see the diagnostic, then restore it.

Do not use a test file such as `Hello.test.rx` as the first program.

## Related topics

- **Previous:** [Installation](./Install.md)
- **Next:** [Run a Program](./Run.md)
