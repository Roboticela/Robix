# Comments

**CHAPTER 01 — GETTING STARTED**

## Read this first

- [Welcome](./Welcome.md)
- [Installation](./Install.md)
- [Your First Robix Program](./Hello.md)
- [Run a Robix Program](./Run.md)

## Overview

A comment is a note written in source code. The Robix interpreter and compiler ignore comments when they run or build the program.

Comments explain why code exists. They do not change the program output.

## Definition

Robix provides two comment forms:

| Form | Syntax | Scope |
| --- | --- | --- |
| Line comment | `// text` | From `//` to the end of the line |
| Block comment | `/* text */` | From `/*` through `*/` |

## Syntax

```robix
// A note about the next line

/* A note
   that covers
   more than one line */
```

## Components

| Component | Meaning |
| --- | --- |
| `//` | Starts a single-line comment |
| `/*` | Starts a block comment |
| `*/` | Ends a block comment |
| Comment text | An explanation ignored by the compiler |

## Code example

Save this program as `Comments.rx`:

```robix
Package Robotics.Comments;

Import Robix.Core;

// Print a greeting before the program returns.
Public Function Main() -> ExitCode {
    /* This text is a comment.
       It does not appear in the console. */
    Print("Hello");
    Return ExitCode.Success;
}
```

## Output

Running the program prints only the value of `Print`:

```text
Hello
```

The comments do not print or change the result.

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `// Print a greeting before the program returns.` is a one-line comment.
2. `/*` starts a comment that contains a line break.
3. `*/` ends that block comment.
4. The interpreter skips both comments.
5. `Print("Hello")` is the only instruction that writes text.

## Run the program

```text
Robix Comments.rx
```

On Windows:

```text
Robix.exe Comments.rx
```

## Important notes

- Comments are for people reading the source.
- The interpreter and compiler ignore comment text.
- A line comment does not require an ending marker.
- A block comment must end with `*/`.
- Do not place executable instructions inside a comment.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| Comment text appears in an error | The comment marker is missing or misplaced | Add `//` or a complete `/* ... */` block |
| The compiler rejects text after `//` | Text continues on the next line | Add `//` to every new comment line |
| `*/` is missing | A block comment is unfinished | Add `*/` before the next statement |

## Try this

1. Add `//` before `Print("Hello")` and predict that nothing prints.
2. Remove `//` and run the program again.
3. Replace the block comment with a two-line explanation of `Return ExitCode.Success`.

## Related topics

- **Previous:** [Run a Robix Program](./Run.md)
- **Next:** [Names](./Names.md)
