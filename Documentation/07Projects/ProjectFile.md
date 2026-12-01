# Project Files

A `.rxp` file describes the sources, target, outputs, and tasks for one Robix project. `Robix Build` reads it from the current directory. The project parser accepts named blocks and string lists.

```text
Project "Demo"
{
    Type: Executable;
    Version: "1.0.0";

    Defaults
    {
        Configuration: Release;
        Target: WindowsX64;
    }

    Platforms
    {
        Include: Windows;
        Include: Linux;
    }

    Architectures
    {
        Include: X64;
    }

    Files
    {
        Include: ["Source/**/*.rx"];
        Exclude: ["Tests/**"];

        File "Source/Main.rx"
        {
            Type: Executable;
        }
    }

    Outputs
    {
        Executable "Frontend"
        {
            Entry: "Source/Main.rx";
            Output: "Build/Frontend/";
        }
    }

    Compilation
    {
        DefaultTarget: LinuxX64;
        Targets
        {
            LinuxX64;
            WindowsX64;
        }
    }

    Tasks
    {
        Task "Build"
        {
            DependsOn: ["Restore"];
            Compile: Source;
        }
    }
}
```

`--Target` overrides `Defaults.Target`, which overrides `Compilation.DefaultTarget`; when none is set, Robix selects the host target. A `Defaults` block may also specify `Platform` and `Architecture` instead of `Target`. `Platforms`, `Architectures`, and `Compilation.Targets` restrict the chosen target. The current native compiler emits `WindowsX64` and `LinuxX64`; other recognized targets are rejected until their backends exist.

Each `Outputs.Executable` declares an independent entry file. Robix checks project source files, then invokes `Robixc` for each output. `Defaults.Output` names the executable used by `Robix Run`; a project with one declared executable uses it automatically. By default, artifacts are written beneath the configured `Output.Directory`, target folder, and output name. An executable `Output` may instead name a destination path or directory. Windows output receives `.exe` from the compiler.

`Outputs.Library` compiles a source unit through `Robixc Library`. Set `Entry` to its `.rx` source; if a library output has a name, it must match the source's package folder. Without `Output`, the library is written under `Build/<package>/<target>/`. A custom `Output` writes an additional copy at that file path while preserving the canonical package artifact used by imports. Windows emits a `.dll`, while Linux emits an `.o`.

`Compilation.Parallel: true` builds independent executable outputs in parallel. The `--Parallel` and `--Sequential` command-line options override that setting. Other project metadata properties are parsed but do not yet affect builds.

Source discovery supports `Source.Include`/`Exclude`, `Files.Include`/`Exclude`, explicit `Files.File` declarations, and top-level `Group` include patterns. Project-level `If` blocks are evaluated against the selected configuration and target. `When: Target == WindowsX64;` (or another supported condition) can restrict a file, group, or output to the active build settings. `.test.rx` and `.tests.rx` files are not included as production sources. A file with `Type: Test` is also excluded.

Standalone project tests use a `Tests` block:

```text
Tests
{
    Include: ["Tests/**/*.test.rx", "Tests/**/*.tests.rx"];
    Exclude: ["Tests/Integration/**"];
    RunAfterBuild: true;
}
```

`Robix Test` selects files matching `Tests.Include` minus `Tests.Exclude`; the default include is `Tests/**/*.test.rx`. Each test file is run against its production source, matched by relative companion path or unique filename stem. Test files must end in `.test.rx` or `.tests.rx`; a missing or ambiguous source match is an error. `RunAfterBuild: true` runs the same test selection after a successful compile.

`DependsOn` and `After` accept one task name or a string list and run prerequisites first. A task named by another task's `Before` property is run before that task. Completed tasks are only run once per task invocation, and cycles fail with a diagnostic. `When` and `If` conditions support `==`, `!=`, unary `!`, `&&`, `||`, and truth checks; parentheses group conditions, and `&&` binds more tightly than `||`. Built-in task actions include `Compile`/`Build`, `Restore`, `RunTests`, `Run`, `Package`/`Publish`, `Delete`, and `CreateDirectory`.

Project syntax, validation, task, package, and test failures use the shared `Diagnostic` structure. Printed errors include a stable code and line/column; when available they also include expected and actual values and a suggested correction. `ProjectEngine.DiagnosticsOf()` exposes the structured diagnostics to callers. Project codes are `RX200` (fallback), `RX201` (syntax/configuration), `RX202` (task graph/action), `RX203` (source/build/output), `RX204` (dependency/package), and `RX205` (tests).

## Current limits

- Library dependency/link graphs, static/shared library modes, and multiple library formats are not implemented.
- `Restore` supports direct local source packages only: it accepts either `Packages/<name>/<leaf>.rx` or `Packages/<name>/<name>.rx`, then uses an exact installed version or installs a matching local package source into a flat `Packages/Installed/<name>` folder. A source folder without a manifest is treated as version `1.0.0`; conflicting versions of the same package in one project are rejected. Successful restores with package dependencies write a `Robix.lock` containing direct package versions and source fingerprints; `Robix Restore --Locked` requires an exact match and does not update the lockfile. Projects without package dependencies do not need a lockfile. Registry downloads, transitive resolution, and package-source configuration are not implemented; unavailable packages fail explicitly.
- External `Execute` tasks, environment injection, input/output tracking, continue-on-error, and process permission prompts are not implemented; such task properties fail explicitly.
- `Assets`, `Copy`, `Linking`, `Resources`, `Signing`, `Publishing`, `Advanced`, and workspace sections are rejected. `Generate` currently creates a directory only.
- Environment profiles and platform-specific linking are not implemented. Conditions support equality, inequality, negation, grouping, AND, OR, and truth checks.
- Incremental dependency graphs, build caching, parallel dependency scheduling, workspaces, signing, and publishing are not implemented. `Package` currently writes a small manifest.
- macOS, WebAssembly, bare-metal, ARM64, and other listed targets are recognized but not emitted by the current compiler backends.
