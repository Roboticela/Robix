# Robix repository architecture

Develop the toolchain in the Git worktree containing `Bootstrap/Build.py`. The [repository checker](../../Tools/CheckRepository.py) resolves this checkout from the script location and checks it against Git.

## Source and execution boundaries

- `Bootstrap/Source` and `Bootstrap/Include` contain the C++ recovery seed and public-tool drivers. The [Robix implementation under Source](RobixToolchain.md) provides separate compiler and interpreter entry points with one shared translator. The [bootstrap guide](../../Bootstrap/README.md) describes the recovery chain, supported configurations, and build commands.
- The [compiler entry](../../Bootstrap/Source/Compiler/Main.cpp) links the native backend. The [interpreter entry](../../Bootstrap/Source/Interpreter/Main.cpp) links the execution and REPL backend. Both link the same [verified frontend](../../Bootstrap/Source/Shared/VerifiedFrontend.cpp).
- The shared driver parses common command options and owns source I/O, temporary workspaces, diagnostic and exit rendering, and tool version reporting. Both drivers call the same seed for package imports, semantic analysis, ownership verification, and memory-growth checks. The managed test and project commands use the same manifest parser, dependency store, test selection, and target catalog.
- Reusable language values and exit codes belong to `Robix.Core`, checked language extensions to `Robix.Language`, and managed memory primitives to `Robix.Memory`. The shared driver checks its include graph before linking and receives executable-specific callbacks through `ToolActions`.
- The [interpreter architecture](Interpreter.md) records verification gates, session ownership, and managed commands.
- `Native` holds LLVM bindings and platform-specific runtime glue. The [repository layout tests](../../Tests/RepositoryLayout.py) exercise both public entry points.
- [Native binding contracts](NativeBindings.md) describe ABI ownership and platform responsibilities. [Built-in package layout](BuiltinPackages.md) describes the official source, native artifact, and release boundaries.
- [Project templates](ProjectTemplates.md) describe user project discovery and Application, Canvas, and Bedrock layouts.

## Generated output and releases

The development build defaults to `Build/Bootstrap`. The release generator also accepts an explicit output path, for example `Build/Distribution`. The repository owns the [staging implementation](../../Distribution/Stage.py). The installed toolchain uses the [installation layout and manifest](../../Bootstrap/Layout.py).

The [Phase 2 specification](../../Documentation/Phase2Acceptance.md) defines source-language contracts. This directory records repository and implementation architecture.

## Root directory ownership

| Directory | Owner | Purpose |
| --- | --- | --- |
| `Benchmarks` | Performance maintainers | Matched Robix and C performance workloads |
| `Bootstrap` | Bootstrap maintainers | C++ recovery seed, drivers, public headers, and build orchestration |
| `Build` | Build tooling | Disposable output and temporary build products |
| `Distribution` | Release maintainers | Release staging implementation |
| `Documentation` | Documentation maintainers | Toolchain guides, current language specifications, and acceptance evidence |
| `Examples` | Language maintainers | Runnable and rejected Edition 1 examples |
| `Native` | Native toolchain maintainers | LLVM bindings and native runtime glue |
| `Packages` | Package maintainers | Built-in package sources and the local installed-package store |
| `Phases` | Project maintainers | Implementation checklists and completion ledger |
| `Source` | Language toolchain maintainers | Robix-written toolchain implementation |
| `Specifications` | Architecture maintainers | Repository architecture and implementation boundaries |
| `Tests` | Conformance maintainers | Automated development and distribution tests |
| `Tools` | Development tooling maintainers | Contributor commands such as the repository checker |

Robix-managed directories begin with an uppercase letter and use ASCII letters or digits. Existing technical abbreviations such as `LLVM` retain their spelling. Package paths may use qualified names whose components all follow PascalCase. Root ownership and naming checks cover tracked and non-ignored new files in the development checkout.

## External tool conventions

The source checkout tracks bootstrap, Robix, native binding, build, package, grammar, test, and specification sources. Generated builds, caches, staging output, native objects, and user package installs stay out of Git. The current project has no tracked bootstrap binaries. A future exception requires a provenance record and a review of how to recreate it from source.

The checkout uses LF text, with CRLF for Windows batch files. The editor configuration sets UTF-8, final newlines, and spaces for new edits. Run `python -B Tools/CheckRepository.py --Tracked` in a clean clone. Run `python -B Tools/CheckRepository.py --Staged` before committing, or enable it with `git config core.hooksPath Tools/GitHooks`. The staged check looks for common credential formats and reports filenames only.

To reproduce a build, check out the recorded revision, obtain the recorded LLVM and host dependencies, and follow the bootstrap guide. Generation metadata records the input tree identity separately from the last Git commit, so a development build can identify local source changes.

Git owns `.git`. GitHub owns `.github`, `.github/actions`, and `.github/workflows` for discovery. Visual Studio Code owns `.vscode` at the worktree root. These exceptions apply at their declared locations. Ordinary managed descendants still follow PascalCase.

The [release descriptor](../../Bootstrap/Release.rxp) supplies the version, language edition, manifest schema, package compatibility scheme, and ABI identifiers. The build embeds the selected channel and actual LLVM version in both public drivers. Bootstrap generations record their producing compiler, target, revision, and artifact digests. [Native notice provenance](../../Distribution/Notices/Provenance.json)

External tools recognize filenames such as `.editorconfig`, `.gitattributes`, `.gitignore`, `CMakeLists.txt`, `CMakePresets.json`, and `__init__.py`. Generated bytecode and `__pycache__` directories are ignored by Git.
## Architecture verification

Build the bootstrap and stage a release for the current host. Run `python -B Bootstrap/Build.py --BuildDir <bootstrap> phase3-check <staged-release>` from the checkout to exercise the repository boundaries. CMake and a C++17 toolchain build and test Seed independently in a temporary directory. Use a developer shell on Windows and pass `--CMake <path>` when CMake is outside PATH. The remaining checks use isolated project and distribution fixtures.
