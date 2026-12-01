# Project Files

A `.rxp` file describes the sources, target, outputs, and tasks for one Robix project. `Robix Build` reads it from the current directory. The project parser accepts named blocks and string lists.

```text
Project "Demo"
{
    FormatVersion: "1.0";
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

`FormatVersion` is optional for compatibility and defaults to `1.0`; any other value is rejected. Unknown project properties, sections, and settings in supported sections are errors. `Author`, `Company`, `License`, `Homepage`, `ProductName`, `Copyright`, `Repository`, `ProjectId`, `Guid`, `ApplicationId`, `MinimumRobixVersion`, `MinimumOperatingSystem`, `Tags`, and `Visibility` are recognized metadata; `Robix Info` displays common fields and package manifests preserve the distributable metadata. These metadata fields do not change compilation.

`--Target` overrides `Defaults.Target`, which overrides `Compilation.DefaultTarget`; when none is set, Robix selects the host target. A `Defaults` block may also specify `Platform` and `Architecture` instead of `Target`. `Platforms`, `Architectures`, and `Compilation.Targets` restrict the chosen target. The current native compiler emits `WindowsX64` and `LinuxX64`; other recognized targets are rejected until their backends exist.

`Defaults.Environment` selects a profile from `Environments` (or the legacy `Configurations` section). A profile can set `Configuration` or `BasedOn` to `Debug`, `Development`, or `Release`; otherwise `Optimization` maps `None`, `Balanced`, and `Speed`/`Maximum` to those configurations. `DebugSymbols` controls Robixc's symbol output. `Compilation` accepts `CrossCompile`, `DefaultTarget`, `Targets`, `Parallel`, `Optimization`, `DebugSymbols`, and `Intermediate`; unsupported settings are validation errors.

`Directories.Output`, `Directories.Intermediate`, and `Directories.Assets` configure the output, temporary, and default asset-copy directories. They take precedence over the legacy `Output.Directory` and `Output.IntermediateDirectory` settings. Other `Directories` properties are rejected until implemented.

Each `Outputs.Executable` declares an independent entry file. Robix checks project source files, then invokes `Robixc` for each output. `Defaults.Output` names the executable used by `Robix Run`; a project with one declared executable uses it automatically. By default, artifacts are written beneath the configured output directory, target folder, and output name. An executable `Output` may instead name a destination path or directory. Windows output receives `.exe` from the compiler.

`Outputs.Library` compiles a source unit through `Robixc Library` before executable outputs are built. Set `Entry` to its `.rx` source, or associate it with a `Files.File` declaration using `Type: Library` and `Output: <library-name>`. Without `Output`, the library is written under `Build/<library-name>/<target>/`. A custom `Output` writes an additional copy at that file path while preserving the canonical package artifact used by imports. Windows emits a `.dll`, while Linux emits an `.o`.

`Compilation.Parallel: true` builds independent executable outputs in parallel. The `--Parallel` and `--Sequential` command-line options override that setting. Other project metadata properties are parsed but do not yet affect builds.

Source discovery supports `Source.Include`/`Exclude`, `Files.Include`/`Exclude`, explicit `Files.File` declarations, and top-level `Group` include patterns. Files under `Packages/` are excluded from project production sources; imported packages are compiled through their import graph. Project-level `If` blocks are evaluated against the selected configuration and target. `When: Target == WindowsX64;` (or another supported condition) can restrict a file, group, or output to the active build settings. `.test.rx` and `.tests.rx` files are not included as production sources. A file with `Type: Test` is also excluded.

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

`Robix Tasks` lists declared tasks and `Robix Task <name>` runs one. `DependsOn` and `After` accept one task name or a string list and run prerequisites first. A task named by another task's `Before` property is run before that task. Completed tasks are only run once per task invocation, and cycles fail with a diagnostic. `When` and `If` conditions support `==`, `!=`, unary `!`, `&&`, `||`, and truth checks; parentheses group conditions, and `&&` binds more tightly than `||`. Built-in task actions include `Compile`/`Build`, `Restore`, `RunTests`, `Run`, `Package`/`Publish`, `Delete`, and `CreateDirectory`.

`Execute` supports an allowlist of internal commands only: `Robix Build`, `Clean`, `Restore`, `Test`, `Run`, `Pack`, `Publish`, and `Check`. A command may include `--Configuration Debug|Development|Release`; `Arguments` can provide that optional configuration pair. These actions run inside the project engine and do not invoke a shell. External commands and `Type: Process` are rejected; arbitrary project-provided processes are not enabled.

`Assets.Include` patterns select files to copy after a successful build; `Assets.Exclude` removes matches, and `Assets.Output` or `Assets.Destination` selects the destination directory. `PreserveStructure` defaults to true; setting it to false flattens files and reports name collisions instead of silently overwriting one. The default destination is `<Output.Directory>/<Target>/Assets`, and paths below it preserve their project-relative layout. `Copy.Rule` declares a source file or directory and a destination; a simple top-level `Copy` with `From` and `To` is also supported:

```text
Assets
{
    Include: ["Assets/**"];
    Exclude: ["Assets/Source/**"];
}

Copy
{
    Rule "Documentation"
    {
        From: "Documentation";
        To: "Build/Documentation";
        When: Configuration == Release;
    }
}
```

Copy rules run after build outputs are produced. A directory copy preserves paths relative to its source directory; a file copy to a destination ending in `/` or `\` keeps the source file name. The `Copy` task action accepts `From` and `To` properties with the same file/directory behavior. Copy failures are reported as project diagnostics. Copies overwrite existing destination files.

Project syntax, validation, task, package, and test failures use the shared `Diagnostic` structure. Printed errors include a stable code and line/column; when available they also include expected and actual values and a suggested correction. `ProjectEngine.DiagnosticsOf()` exposes the structured diagnostics to callers. Project codes are `RX200` (fallback), `RX201` (syntax/configuration), `RX202` (task graph/action), `RX203` (source/build/output), `RX204` (dependency/package), and `RX205` (tests).

## Current limits

- `Robixc` resolves, tests, compiles, hashes, and links direct and transitive source-package imports. Project-declared library output graphs, static/shared library modes, and multiple library formats are not implemented.
- `Restore` resolves local source packages recursively through each package's `Import` declarations. It accepts either `Packages/<name>/<leaf>.rx` or `Packages/<name>/<name>.rx`, then uses an exact installed version or installs a matching local package source into a flat `Packages/Installed/<name>` folder. A source folder without a manifest is treated as version `1.0.0`; conflicting direct versions of the same package are rejected. Successful restores with package dependencies write a `Robix.lock` containing the resolved package graph and source fingerprints; `Robix Restore --Locked` requires an exact match and does not update the lockfile. Projects without package dependencies do not need a lockfile. Registry downloads are not implemented; unavailable packages fail explicitly.

`PackageSources.Include` adds local source roots using the same `<root>/<package>/<leaf>.rx` or `<root>/<package>/<package>.rx` layout. Named local sources are also accepted as `Source "Local" { Path: "Packages/Local"; }`. Paths are relative to the project file unless absolute. The default `Packages` and built-in locations take precedence; configured roots are searched before installed packages. Registry URLs and priority ordering are not implemented.

`Build` and `Run` restore declared dependencies before compiling, even when the custom `Build` task does not explicitly depend on `Restore`. An explicit restore prerequisite is safe and runs only once within that project invocation.
- External `Execute` tasks, environment injection, input/output tracking, continue-on-error, and process permission prompts are not implemented; such task properties fail explicitly. Internal allowlisted `Robix` task commands are supported.
- Copy rules and asset copying are supported as described above; `Linking`, `Resources`, `Signing`, `Publishing`, `Advanced`, and workspace sections remain unsupported. `Generate` currently creates a directory only.
- Environment profiles map supported optimization and debug-symbol settings to compiler configurations; arbitrary per-profile compiler/linker settings and platform-specific linking are not implemented. Conditions support equality, inequality, negation, grouping, AND, OR, and truth checks.
- Incremental dependency graphs, build caching, parallel dependency scheduling, workspaces, signing, and publishing are not implemented. `Package` currently writes a small manifest.
- macOS, WebAssembly, bare-metal, ARM64, and other listed targets are recognized but not emitted by the current compiler backends.
