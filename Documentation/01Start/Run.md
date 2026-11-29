# Run a Robix Program

**CHAPTER 01 — GETTING STARTED**

## Read this first

- [Welcome](./Welcome.md)
- [Installation](./Install.md)
- [Your First Robix Program](./Hello.md)

## Overview

`Robix` is the interpreter. It parses, type-checks, and runs a `.rx` source file. It is used for quick development and testing.

## Definition

The run command takes a source path and starts the program at `Main`.

## Syntax

```text
Robix <source-file>
Robix Run <source-file>
```

Both forms run the file. `Robix <source-file>` is the shorter form.

On Windows, use `Robix.exe`:

```text
Robix.exe <source-file>
Robix.exe Run <source-file>
```

## Components

| Component | Meaning |
| --- | --- |
| `Robix` | The interpreter command |
| `Run` | An optional command word |
| `<source-file>` | A path ending in `.rx` |
| `Main` | The entry operation called by the interpreter |
| `Exit` | The final status report |

## Code example

Run the first program from Hello.rx:

```text
Robix Hello.rx
```

On Windows, use:

```text
Robix.exe Hello.rx
```

You can run the explicit form too:

```text
Robix Run Hello.rx
```

## Output

A successful run prints the program output, then a separator and an exit result:

```text
Robix Hello.rx
Hello
--------------------------------
Exit 0  Success  Program completed successfully.
```

The first line identifies the interpreted source. `Hello` is printed by `Print("Hello")`. The final line reports status code `0`.

## Explanation

1. `Robix` finds and starts the interpreter.
2. The interpreter reads the `.rx` source file.
3. The syntax and type checker check the module.
4. `Main` starts the program.
5. `Print` writes text to the console.
6. `Return ExitCode.Success` gives `Main` a successful status.
7. `Robix` prints the `Exit` result.

## Exit codes

| Code | Name | Meaning |
| --- | --- | --- |
| `0` | Success | The program finished successfully |
| `1` | Warning | The command found a warning condition |
| `2` | Execution Error | The source or runtime did not complete |
| `3` | Fatal Error | A fatal execution problem occurred |
| `4` | Invalid Arguments | A command or file argument is invalid |
| `5` | Permission Denied | The operation is not permitted |
| `6` | Resource Unavailable | A required resource is unavailable |
| Higher or custom value | Custom | A nonstandard exit code |

## Important notes

- `Exit 0` means success.
- A nonzero exit code means failure or a custom status.
- `Robix` can run a source file without separately invoking `Robixc`.
- The source file must contain a program entry named `Main`.
- The interpreter still checks syntax and types before running.
- Use `Robix Test` for test companion files.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| `The source file was not found.` | The path does not exist | Check the folder and file name |
| `The module has syntax or type errors.` | `Main` or another declaration is invalid | Read the `RX###` diagnostic and fix the source |
| `Robix` is not found | The tool is not in `PATH` | Use the full path or add `Bin` to `PATH` |
| `Exit 2` or higher | The program did not complete successfully | Read the text beside `Exit` and inspect the source |

## Try this

1. Change `Print("Hello")` to print `Welcome`.
2. Change `Return ExitCode.Success` to `Return ExitCode.WarningExecution` and predict the exit result.
3. Run Hello.rx first, then restore `Return ExitCode.Success`.

## Related topics

- **Previous:** [Your First Robix Program](./Hello.md)
- **Next:** [Comments](./Comments.md)
