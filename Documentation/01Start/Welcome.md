# Welcome to Robix

**CHAPTER 01 — GETTING STARTED**

## Overview

Robix is a cross-platform programming language created for clear code, native performance, and programs that can run across different kinds of devices.

Write the application once. Robix is designed to separate application source from operating-system details, so the same source can target desktop and embedded platforms instead of requiring a separate implementation for every system.

Robix combines modern language syntax, static type checking, memory-management support, built-in testing, low-level control, and native compilation in one toolchain.

It is also designed around the needs of AI agents and robots: keywords use clear PascalCase names, declarations describe behavior with `Explain`, tests check requirements, and errors identify source locations.

## The Robix goal

Robix is intended to support the full application stack:

- Native desktop applications
- Native server and command-line applications
- Web applications
- AI and robotic software
- Cross-platform user interfaces
- Direct 3D scenes and graphics applications

The purpose is to avoid platform-specific rewrites. Application logic, types, tests, and declarations remain readable while `Robixc` selects the target and produces the appropriate native output.

## One source, multiple targets

Robix source is not tied to one computer or shell. The compiler and package system handle platform differences behind the language.

The shipped native targets include Linux and Windows architectures. Native executable and library output is placed under `Build`.

Robix's broader cross-platform design also includes web and browser output. Web support will use the same language rules and source concepts instead of asking the reader to learn a separate language.

## Type safety and predictable behavior

Robix uses types before a program runs. The lexer, parser, name checker, and type checker inspect values and declarations. A function describes its parameters and result in its signature.

```robix
Function Add(Int left, Int right) -> Int
Explain {
    Description: "Add two integers.";
    Input: left = "The first integer";
    Input: right = "The second integer";
    Processing: "Add the two values.";
    Output: "The integer result.";
} {
    Return left + right;
}
```

Robix project settings also include type safety, nullable values, overflow checks, bounds checks, and warnings-as-errors. These tools catch mistakes early instead of leaving them until the program is deployed.

## Memory safety and low-level control

Robix combines safe defaults with direct access to values and machine behavior. It manages common object and collection operations through the runtime while still allowing compiler and system code to control low-level details.

This approach is intended to provide:

- Safe object use
- Clear ownership and lifetime rules
- Bounds checking where enabled
- Direct native control for advanced programs
- Native performance close to C and C++, with optimizations that can remove unnecessary work

Robix is not an interpreted-only language. The interpreter is for quick runs and tests. `Robixc` creates native programs for production use.

## Testing is part of the language

Tests sit beside source code. A companion `.test.rx` or `.tests.rx` file checks that a function behaves as specified.

```robix
Test Add {
    Case "add two values" {
        Input: left = 2, right = 3;
        Assert: Add(left, right) == 5;
    }
}
```

Tests help a person or an AI agent change code without losing confidence. `Robix Test` runs tests. `Robixc` does not compile test companion files.

## Designed for AI and robotics

Robix is designed to be easy for both people and AI systems to read:

- PascalCase keywords are visually consistent.
- Variables and parameters use camelCase; functions, types, and classes use PascalCase; constants use UPPER_SNAKE_CASE.
- Every function can include an `Explain` block.
- Types make each declaration clear.
- Tests describe expected behavior.
- Diagnostics include source code and `RX###` message codes.
- Native, robot, UI, graphics, and web concepts use the same language families.

An AI agent can inspect a typed declaration, understand its inputs and output, run its tests, and change it with less guessing. This makes Robix suitable for AI-assisted software development and robotic systems that must remain predictable.

## UI and 3D support

Robix includes dedicated file formats for visual applications:

| File kind | Purpose |
| --- | --- |
| `.rxu` | User-interface document with HTML/XML-like tags and Robix expressions |
| `.rx3d` | 3D scene document |

A `.rxu` interface should describe visual structure directly in the same application instead of adding a wrapper framework around an unrelated web program.

A `.rx3d` scene should describe nodes, meshes, cameras, lights, materials, and transforms directly in one cross-platform application.

## Interpreter and compiler

`Robix` is the interpreter. It reads a `.rx` source file and runs it directly for fast development, tests, scripts, and interactive tasks.

`Robixc` is the native compiler. It checks the source, lowers it to Robix intermediate code, emits native assembly, and builds executable or library output.

| Tool | Main use |
| --- | --- |
| `Robix` | Quick run, test, check, and interactive development |
| `Robixc` | Native application and library builds |

## Execution flow

```text
.rx source
    |
    +-- Robix  --> read, check, and run quickly
    |
    +-- Robixc --> lower, emit, link, and build natively
```

Use `Robix` while learning or changing a program. Use `Robixc` when the program is ready for deployment.

## Important notes

- Robix source is text, while a native executable is platform-specific output.
- Keywords use PascalCase: `Function`, `If`, `Return`, and `String`.
- Names follow the language convention: camelCase variables, PascalCase functions/types/classes, and UPPER_SNAKE_CASE constants.

## Related topics

- **Next:** [Install the tools](./Install.md)
