# Phase 3 architecture acceptance

Run `python -B Bootstrap/Build.py --BuildDir <bootstrap> phase3-check <staged-release>` from the checkout. The command verifies the independent C++ Seed build, the repository layout, the native toolchain, and the staged distribution. Use `--ArchitectureOnly` to run section 3.36 by itself. Follow the [installation guide](../Specifications/Architecture/Installation.md) to stage the release.

## Acceptance criteria in checklist order

| Criterion | Verification evidence |
| --- | --- |
| 37.01 | [Repository hierarchy and owner validation](../Bootstrap/Repository.py) checks the development worktree. |
| 37.02 | The standalone [CMake build](../Bootstrap/CMakeLists.txt) builds Seed and runs the smoke and component inventory tests. |
| 37.03 | [Source layout validation](../Bootstrap/ToolchainSource.py) checks the Compiler, Interpreter, and Runtime projects. |
| 37.04 | [Public entry-point tests](../Tests/RepositoryLayout.py) check the two drivers and their source boundaries. |
| 37.05 | [Interpreter verification tests](../Tests/InterpreterVerification.py) compare diagnostics from both public drivers. |
| 37.06 | [Native compiler tests](../Tests/NativeCompiler.py) exercise the [native binding boundaries](../Specifications/Architecture/NativeBindings.md). |
| 37.07 | [Bootstrap generation tests](../Tests/BootstrapGenerations.py) verify retained generations, publication, and rollback. |
| 37.08 | [Built-in package tests](../Tests/BuiltinLayout.py) exercise flat, qualified package directories. |
| 37.09 | [Installed package tests](../Tests/InstalledStorage.py) verify side-by-side versions and independent integrity. |
| 37.10 | [Artifact tests](../Tests/ArtifactFormats.py) verify target-qualified filenames and native formats. |
| 37.11 | [Build layout tests](../Tests/BuildLayout.py) verify intermediate and final output locations and safe cleanup. |
| 37.12 | [Build layout tests](../Tests/BuildLayout.py) verify profile caches, invalidation, and validation before reuse. |
| 37.13 | [Release verification](../Bootstrap/Distribution.py) checks the five-directory end-user installation. |
| 37.14 | [Project template tests](../Tests/ProjectTemplates.py) generate and build Application, Canvas, and Bedrock projects. |
| 37.15 | [Repository architecture](../Specifications/Architecture/Repository.md) and the [Edition 1 specification](Specification/README.md) record development responsibilities. Release verification checks the initially empty installation documentation directory. |
| 37.16 | [Filesystem tests](../Tests/PortablePaths.py) exercise portable naming, Unicode, and discovery. |
| 37.17 | [Version-control policy checks](../Bootstrap/Repository.py) verify ignore rules, staged files, and provenance requirements. |
| 37.18 | [Distribution staging](../Tests/DistributionWorkflow.py) and [installation lifecycle tests](../Tests/InstallationLifecycle.py) verify release relocation, updates, repair, and uninstall. |
| 37.19 | The [Phase 1 constitution record](Phase1Acceptance.md) and completed ledger are checked against the architecture. |
| 37.20 | [Phase 2 specification checks](../Bootstrap/Phase2.py) verify manifest grammar, shared frontend conformance, and runtime compatibility with Edition 1. |
| 37.21 | [Format checks](../Tests/Formats.py) exercise `.rx`, `.test.rx`, and `.rxp`. Both native tools diagnose reserved `.rxu` and `.rx3d` inputs. |
| 37.22 | [Dependency storage checks](../Bootstrap/Phase2.py) verify that requests, pins, and integrity stay in the project manifest. |
| 37.23 | [Fixed-point verification](../Bootstrap/Tools/CheckArtifacts.py) compares generated bootstrap stages while the Robix toolchain keeps stable project and frontend locations. |
| 37.24 | The [Phase 3 checklist](../Phases/3.md#12-directory-structure-decisions-requiring-approval) and the decisions below identify current choices and open work. |
| 37.25 | The handoff below records the accepted Phase 3 inputs for Phase 4. |

## Directory decisions and open work

- Development uses `Source`, `Bootstrap`, `Native`, and `Specifications` as defined in the [repository architecture](../Specifications/Architecture/Repository.md). Release assembly lives in `Distribution` and generates the final root under `Build/Release` by default. The C++ recovery compiler builds as `Seed`.
- [Build and package conventions](../Specifications/Architecture/BuildLayout.md) establish profile-specific intermediates and caches, target-qualified artifact names, and Windows static and import library suffixes. [Package conventions](../Specifications/Architecture/BuiltinPackages.md) record source ownership, when reserved package directories are introduced, which sources ship, and how multiple user-installed versions coexist.
- Robix declarations and native bridges follow the [native binding boundaries](../Specifications/Architecture/NativeBindings.md). Cross-target SDK and sysroot acquisition remains external to release staging. The target registry distinguishes shipped support from reserved targets.
- All 699 criteria are complete. The final four sections verify the exact private library inventory, opt-in guide staging, 21 groups covering 38 conformance suites, and the benchmark catalog with matched arithmetic and helper-call comparisons. [Installation architecture](../Specifications/Architecture/Installation.md), [documentation index](README.md), [conformance guide](../Tests/README.md), [benchmark guide](../Benchmarks/README.md), and [completion record](../Phases/Completed.md#phase-3)

## Phase 4 handoff

Use the verified bootstrap's target catalog and the existing native binding contracts as inputs for selecting LLVM tools, validating triples and CPU architectures, and specifying calling conventions, data layouts, binary formats, and freestanding behavior. Preserve the release layout and manifest formats as those capabilities grow. [Phase 4 checklist](../Phases/4.md)
