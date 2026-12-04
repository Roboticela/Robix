# Phase 2 acceptance and Phase 3 handoff

This record adopts the Edition 1 formal grammar and semantic contracts for subsequent phases. The [Phase 2 checklist](../Phases/2.md) defines the scope, and the [completion record](../Phases/Completed.md#phase-2) records its verified requirements. The [specification registry](Specification/README.md) defines grammar 1.0, stable production identifiers, and conformance fixtures.

## Phase 1 decisions

The [Phase 1 acceptance record](Phase1Acceptance.md) remains the architectural foundation. The following decisions retain its order and resolve its three Edition 1 deferrals.

| Decision | Phase 2 rule and reason | Evidence |
| --- | --- | --- |
| Default variable mutability | `Var` is immutable and `Mut Var` opts into mutation. The verifier can track writes at the declaration and use sites. | [Contract](Specification/Bindings.md) |
| Default ownership | Ownership is exclusive unless sharing is requested explicitly. Each transfer has one live destination. | [Contract](Specification/Ownership.md) |
| Integer width | `Int` and `UInt` alias `Int32` and `UInt32`. Fixed widths preserve portable arithmetic across target ABIs. | [Contract](Specification/Primitives.md) |
| Native-sized integers | `ISize` and `USize` follow pointer width for size and offset arithmetic. | [Contract](Specification/Primitives.md) |
| Default class inheritance | One base class fixes the base layout and override chain. | [Contract](Specification/Interfaces.md) |
| Interface implementation | Multiple interfaces are allowed with explicit declaration and checked projection and dispatch. | [Contract](Specification/Interfaces.md) |
| Integer overflow | Checked arithmetic is the default. Explicit wrapping and saturating operations expose the chosen policy. | [Contract](Specification/Arithmetic.md) |
| Nullability | A `?` annotation permits null values. Presence checks, narrowing, and safe access govern use. | [Contract](Specification/Nullability.md) |
| Standard syntax imports | The Kernel profile uses explicit imports, Standard enables bundled syntax, and Compatibility preserves existing sources. Profiles bound the grammar visible to each unit. | [Contract](Specification/SyntaxRegistry.md) |
| Semicolons | Source statements use their specified terminators. The REPL fills in a terminator only for supported complete submissions. | [Contract](Specification/Interactive.md) |
| Exception support | Package activation exposes exception syntax. Verified matching, unwinding, and cleanup execute in the shared frontend and runtime. | [Contract](Specification/Errors.md) |
| Shared ownership | Sharing and weak handles are explicit reference-counted services. Deterministic lifetime rules remain visible to callers. | [Contract](Specification/Ownership.md) |
| Uncertain memory growth | Growth checks use verified bounds, resets, budgets, and trusted contracts. Strict verification rejects unresolved growth. | [Contract](Specification/MemoryGrowth.md) |
| String representation | Edition 1 bootstrap strings use immutable static UTF-8 storage with a trailing NUL. A string view borrows the bytes. Dynamic owned text and its ABI stay outside the accepted bootstrap subset. | [Contract](Specification/StringLiterals.md) |
| Generic implementation | Specialization substitutes arguments at compile time, with constraint and inference checks before use. | [Contract](Specification/Generics.md) |
| Exit-code reporting | Hosted applications can return named operating-system statuses. Machine-readable and quiet callers can choose their reporting policy. | [Contract](Specification/ExecutionUnits.md) |
| Compiler warnings | The diagnostic policy distinguishes advisory compiler warnings from mandatory verification performed by both public tools. | [Contract](Specification/Verification.md) |
| Syntax extensions | An import and a bounded declarative contract control syntax availability. Expanded code goes through ordinary verification. | [Contract](Specification/SyntaxRegistry.md) |
| C++ bootstrap retirement | Keep the reproducible C++ seed and qualify self-hosted stages against the shared subset before expanding their scope. | [Contract](Toolchain.md) |

## Approved architectural decisions

| Decision | Rule and reason | Evidence |
| --- | --- | --- |
| Grammar version and rule identity | Edition 1 grammar 1.0 uses stable production identifiers. Additive revisions and edition changes follow the compatibility policy. | [Contract](Specification/README.md) |
| Syntax visibility | Each compilation unit establishes its profile and imports before using package grammar. Expansion respects the normal verifier. | [Contract](Specification/SyntaxRegistry.md) |
| Ownership and memory | Scope cleanup, explicit release, and opt-in reference counting make resource ownership observable without a required garbage collector. | [Contract](Specification/Ownership.md) |
| Concurrency | The bootstrap uses structured single-threaded scheduling. Task ownership and cleanup are verified, and locks and bounded channels have explicit effects. | [Contract](Specification/ControlFlow.md) |
| Native access | Unsafe code declares its permission, layout, calling convention, and memory effects as required by the applicable operation. | [Contract](Specification/NativeAccess.md) |
| Application and test boundaries | Hosted status, test selection, verification, and execution have distinct entry contracts. Reports retain outcomes for each stage. | [Contract](Specification/ExecutionUnits.md) |
| Project configuration | Project, package, workspace, and toolchain declarations use `.rxp`. Exact dependency records live beside their requested versions in this format. | [Contract](Specification/ExecutionUnits.md) |
| Verification gate | Both public tools share mandatory source and typed-instruction verification before LLVM publication. Final diagnostic numbers belong to Phase 5. | [Contract](Specification/Verification.md) |
| Current host coverage | The acceptance run exercised Windows x64. Platform qualification and self-hosted expansion are tracked separately. | [Contract](Toolchain.md) |

## Acceptance criteria in checklist order

| Item | Accepted contract and verification evidence |
| --- | --- |
| 52.01 | Lexical categories, encoding, trivia, numeric literals, and strings have positive and rejected source cases. [Specification](Specification/LexicalGrammar.ebnf) [Verification](../Tests/LexicalWorkflow.py) |
| 52.02 | The Edition 1 entry points, kernel productions, type grammar, and block parser match their registered fixtures. [Specification](Specification/KernelGrammar.ebnf) [Verification](../Tests/CompilationUnits.py) |
| 52.03 | The keyword and modifier suites exercise activation, casing, and contextual positions. [Specification](Specification/KernelKeywords.md) [Verification](../Tests/KeywordWorkflow.py) |
| 52.04 | The syntax registry resolves package ownership, activation, versions, and conflicts. [Specification](Specification/PackageGrammar.ebnf) [Verification](../Tests/SyntaxRegistry.py) |
| 52.05 | The operator suites verify precedence, associativity, arithmetic, and conversions. [Specification](Specification/Operators.md) [Verification](../Tests/Operators.py) |
| 52.06 | Bindings, expressions, calls, and callable values pass their shared frontend checks. [Specification](Specification/Bindings.md) [Verification](../Tests/Bindings.py) |
| 52.07 | Types, primitive aliases, generics, and nullability pass their type checks. [Specification](Specification/Types.md) [Verification](../Tests/TypeGrammar.py) |
| 52.08 | Procedural control flow, class and struct rules, interfaces, and properties pass their tests. [Specification](Specification/Classes.md) [Verification](../Tests/Classes.py) |
| 52.09 | Ownership transfers, loan conflicts, and lifetime boundaries pass their tests. [Specification](Specification/Ownership.md) [Verification](../Tests/OwnershipTransfers.py) |
| 52.10 | Explicit release and automatic cleanup pass ownership, lifecycle, and memory tests. [Specification](Specification/Ownership.md) [Verification](../Tests/Lifecycle.py) |
| 52.11 | Mandatory memory-safety checks reject invalid programs in both public tools. [Specification](Specification/Ownership.md) [Verification](../Tests/OwnershipTransfers.py) |
| 52.12 | Strict growth and retention checks validate budgets, bounds, and resets. [Specification](Specification/MemoryGrowth.md) [Verification](../Tests/MemoryGrowth.py) |
| 52.13 | Unsafe boundaries, native layout, assembly, and foreign calls pass the native-access checks. [Specification](Specification/NativeAccess.md) [Verification](../Tests/NativeAccess.py) |
| 52.14 | Typed errors and executable cleanup paths pass lifecycle and diagnostic tests. [Specification](Specification/Errors.md) [Verification](../Tests/Lifecycle.py) |
| 52.15 | Structured tasks, cancellation, locks, and bounded channels pass their conformance tests. [Specification](Specification/ControlFlow.md) [Verification](../Tests/SyntaxRegistry.py) |
| 52.16 | Extension activation, bounded expansion, and package validation pass their tests. [Specification](Specification/SyntaxRegistry.md) [Verification](../Tests/SyntaxRegistry.py) |
| 52.17 | Hosted entry points enforce typed exit statuses and reporting policy. [Specification](Specification/ExecutionUnits.md) [Verification](../Tests/ExitCodes.py) |
| 52.18 | Selective tests verify only the chosen dependency closure and report execution separately. [Specification](Specification/ExecutionUnits.md) [Verification](../Tests/TestingWorkflow.py) |
| 52.19 | The bootstrap parser accepts each `.rxp` role and rejects invalid members, duplicate properties, and malformed input. [Specification](Specification/ExecutionUnits.md) [Manifest conformance](../Bootstrap/Phase2.py) |
| 52.20 | The REPL recognizes complete and continued entries and preserves verified session state. [Specification](Specification/Interactive.md) [Verification](../Tests/InteractiveSyntax.py) |
| 52.21 | Source and typed verification occur before invalid programs can publish LLVM output. [Specification](Specification/Verification.md) [Verification](../Tests/Diagnostics.py) |
| 52.22 | All 21 grammar questions have a disposition. Seven shared fixtures compare the seed and self-hosted translator. [Specification](Specification/Ambiguities.md) [Verification](../Bootstrap/Phase2.py) |
| 52.23 | The Phase 1 gate and decision crosswalk verify the adopted foundation and resolve its three deferrals. [Specification](Specification/Primitives.md) [Verification](../Bootstrap/Phase2.py) |
| 52.24 | The ownership example uses explicit runtime allocation and cleanup. The freestanding IR carries no hosted allocator or garbage collector. [Specification](Specification/Ownership.md) [Verification](../Bootstrap/Phase2.py) |
| 52.25 | The project parser accepts version and integrity pins inside `.rxp` and rejects separate dependency or lock records. [Specification](Specification/ExecutionUnits.md) [Verification](../Bootstrap/Phase2.py) |
| 52.26 | Both public drivers and the project format rules reject `.rxu` and `.rx3d` as reserved. [Specification](Specification/CompilationUnits.md) [Verification](../Bootstrap/Phase2.py) |
| 52.27 | The architectural record gives each decision a reason and a specification reference. [Specification](Specification/Verification.md) [Verification](../Bootstrap/Phase2.py) |
| 52.28 | The acceptance gate reconciles checklist totals, validates evidence references, and verifies the Phase 3 handoff. [Specification](Specification/README.md) [Verification](../Bootstrap/Phase2.py) |

## Verification

From a development checkout, build the bootstrap with `python -B Bootstrap/Build.py build`. Run `python -B Bootstrap/Build.py phase2-check` to exercise the acceptance evidence in checklist order. Pass `--Criterion 52.01` to run one criterion, or `--RecordOnly` to validate the published record without executing the integration suites. The standard bootstrap verification also validates the published record.

The Edition 1 acceptance checks cover the initial grammar and its documented implementation boundaries. The self-hosted translator shares the checked subset described in the [ambiguity dispositions](Specification/Ambiguities.md). Current native execution evidence covers Windows x64. Target qualifications are tracked in the [toolchain documentation](Toolchain.md).

## Phase 3 entry rule

Use the accepted grammar and semantic contracts as the implementation reference for the [Phase 3 repository and distribution architecture](../Phases/3.md) and subsequent phases. Keep the approved source roles, package and configuration boundaries, and development and installed layout constraints visible as the toolchain grows. Record behavior changes through the specification's edition and conformance rules.
