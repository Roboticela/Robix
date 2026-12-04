01.01 Define Robix as a general-purpose, statically typed, native programming language.
01.02 Establish object-oriented programming as the primary programming paradigm.
01.03 Support procedural programming without requiring classes.
01.04 Support functional, generic, declarative and compile-time programming.
01.05 Establish C-class native performance as a measurable engineering objective.
01.06 Establish C-level hardware and memory control as a fundamental requirement.
01.07 Prioritize simple, concise and readable syntax comparable to Python and JavaScript.
01.08 Establish the minimal compiler kernel philosophy.
01.09 Move nonessential syntax and functionality into packages.
01.10 Require predictable and explicitly defined program behaviour.
01.11 Prohibit unnecessary duplication of language constructs.
01.12 Establish backward compatibility and language evolution principles.
02.01 Select C++ as the initial bootstrap implementation language.
02.02 Require native compilation of the C++ bootstrap.
02.03 Prohibit garbage-collected runtimes in the bootstrap implementation.
02.04 Use LLVM bindings for machine-level compilation.
02.05 Define the minimum language subset required for self-hosting.
02.06 Develop Robix source examples alongside bootstrap features.
02.07 Begin implementing foundational packages in .rx as soon as the bootstrap supports them.
02.08 Develop Robix-written compiler components alongside the bootstrap implementation.
02.09 Transition compiler development to Robix once the required core functionality is available.
02.10 Define a staged bootstrap chain from C++ to self-hosted Robix.
02.11 Require the self-hosted compiler to compile its own source.
02.12 Preserve the C++ bootstrap as a documented recovery and portability path.
02.13 Minimize permanent C++ dependencies to necessary native bindings and platform facilities.
02.14 Require reproducible and independently verifiable bootstrap builds.
03.01 Require PascalCase for language keywords.
03.02 Require PascalCase for classes, structs, interfaces and enumerations.
03.03 Require PascalCase for functions, methods and properties.
03.04 Require PascalCase for generic type parameters.
03.05 Require PascalCase for package and namespace names.
03.06 Require PascalCase for attributes and enumeration members.
03.07 Require camelCase for local and global variables.
03.08 Require camelCase for function and constructor parameters.
03.09 Require camelCase for object fields.
03.10 Require UPPER_SNAKE_CASE for constants.
03.11 Require PascalCase for Robix source filenames and project names.
03.12 Require PascalCase for Robix-managed directory names.
03.13 Use full descriptive names for APIs and declarations.
03.14 Permit familiar abbreviations such as Var, Const, Mut, Ref, Ptr, Async, Struct, Enum, Extern and Asm.
03.15 Permit established numeric and technical abbreviations such as Int, UInt, Bool, Char, LLVM, HTTP and SIMD.
03.16 Prohibit unnecessarily abbreviated or ambiguous API names.
03.17 Define exemptions for foreign symbols, assembly instructions and externally controlled names.
03.18 Establish case-sensitive identifiers and package resolution.
04.01 Establish .rx as the general-purpose source format.
04.02 Establish .test.rx as the dedicated test-source convention.
04.03 Establish .rxp as the unified project and package configuration format.
04.04 Reserve .rxu for future user-interface development.
04.05 Reserve .rx3d for future three-dimensional development.
04.06 Exclude implementation of .rxu and .rx3d from the current roadmap.
04.07 Prohibit additional proprietary Robix source extensions.
04.08 Require syntax extensions and compiler extensions to use .rx.
04.09 Require package manifests and workspace definitions to use .rxp.
04.10 Prohibit separate dependency configuration files.
04.11 Prohibit Robix.lock, .rxlock and all separate package lock files.
04.12 Store requested and resolved dependency information inside .rxp.
04.13 Store package integrity records and target-specific dependency information inside .rxp.
04.14 Permit conventional native object, library, executable and assembly formats.
04.15 Permit generated caches and reports as disposable supporting artifacts.
04.16 Require generated build artifacts to remain separate from authoritative project configuration.
05.01 Define the distinction between compiler primitives and public package APIs.
05.02 Establish a minimal globally reserved keyword set.
05.03 Establish contextual keywords for declaration-specific semantics.
05.04 Establish package-defined keywords and grammar extensions.
05.05 Retain fundamental package and import resolution in the kernel.
05.06 Retain fundamental variable and constant declarations.
05.07 Retain functions, calls and return semantics.
05.08 Retain fundamental class, struct and interface semantics.
05.09 Retain fundamental type checking and generic mechanisms.
05.10 Retain basic conditional and loop control flow.
05.11 Retain primitive arithmetic and logical operations.
05.12 Retain fundamental ownership and lifetime verification.
05.13 Retain unsafe-operation boundaries.
05.14 Retain generic attribute recognition.
05.15 Retain controlled intrinsic recognition.
05.16 Retain a minimal syntax-extension registration mechanism.
05.17 Prohibit hardcoding domain-specific functionality into the general-purpose kernel.
05.18 Require justification for every additional kernel keyword or semantic primitive.
06.01 Adopt Var and Const as canonical declaration keywords.
06.02 Adopt Mut, Ref and Ptr as concise memory-related terminology.
06.03 Adopt Struct, Enum, Async, Await, Extern and Asm where applicable.
06.04 Retain descriptive keywords such as Function, Constructor, Destructor and Interface.
06.05 Avoid redundant aliases for canonical syntax.
06.06 Establish a consistent declaration style using name-before-type annotations.
06.07 Support type inference where types can be determined unambiguously.
06.08 Support top-level executable statements through an appropriate standard language profile.
06.09 Support object construction without a mandatory New keyword.
06.10 Establish consistent function and method declaration syntax.
06.11 Establish consistent block and expression conventions.
06.12 Define the boundary between core control flow and package-provided control flow.
06.13 Allow packages to introduce statements, expressions, declarations, modifiers and operators.
06.14 Require explicit or profile-controlled activation of syntax extensions.
06.15 Require deterministic syntax conflict resolution.
06.16 Require hygienic syntax transformations.
06.17 Preserve original source locations through syntax expansion.
06.18 Require expanded syntax to pass mandatory kernel verification.
07.01 Require static and strong typing.
07.02 Support explicit type annotations and controlled inference.
07.03 Define fundamental value and reference semantics.
07.04 Establish fixed-width signed and unsigned integer types.
07.05 Establish target-sized integer representations.
07.06 Establish explicitly sized floating-point representations.
07.07 Support Boolean, character, string and fundamental return types.
07.08 Distinguish compile-time constants from runtime bindings.
07.09 Require definite initialization before reading values.
07.10 Define explicit nullable and non-nullable type semantics.
07.11 Prohibit unsafe implicit narrowing conversions.
07.12 Establish checked, wrapping and saturating arithmetic policies.
07.13 Support generic functions, classes, structs and interfaces.
07.14 Support generic constraints and constant generic parameters.
07.15 Support function types and callable objects.
07.16 Define value equality separately from object identity.
07.17 Require deterministic overload resolution.
07.18 Require consistent type semantics across the compiler and interpreter.
07.19 Support opt-in dynamically typed `Let` bindings that can hold values of any type and whose current type is automatically tracked and updated when reassigned, while preserving static typing as the default.
08.01 Support classes as first-class language constructs.
08.02 Support structs with value semantics.
08.03 Support interfaces and polymorphism.
08.04 Support constructors and deterministic destructors.
08.05 Support fields, methods and properties.
08.06 Support static and instance members.
08.07 Support encapsulation through access modifiers.
08.08 Support single class inheritance and multiple interface implementation.
08.09 Support explicit virtual and overridden methods.
08.10 Support abstract and sealed classes.
08.11 Establish composition as the preferred alternative to unnecessary inheritance.
08.12 Support generic object-oriented abstractions.
08.13 Support independent package-level functions.
08.14 Support procedural programs without wrapper classes.
08.15 Support callable values and closures.
08.16 Avoid mandatory allocation or boxing for primitive values.
08.17 Require all object-oriented abstractions to participate in ownership verification.
09.01 Prohibit tracing garbage collection in Robix programs.
09.02 Prohibit mandatory garbage-collected runtimes in Robix tools.
09.03 Support automatic memory management through ownership.
09.04 Support explicit manual memory management.
09.05 Allow automatic and manual memory management within the same program.
09.06 Allow both memory-management strategies within the same function and object.
09.07 Establish exclusive ownership as the proposed default.
09.08 Support explicit ownership transfer.
09.09 Support borrowed and mutable borrowed references.
09.10 Support deterministic destruction and resource cleanup.
09.11 Support stack, heap and static storage.
09.12 Support arena, region and pool allocation.
09.13 Support custom and target-specific allocators.
09.14 Support raw pointers and direct memory addressing.
09.15 Support explicit conversion between automatic and manual ownership.
09.16 Support optional reference-counted shared ownership without tracing collection.
09.17 Support weak references to address ownership cycles.
09.18 Require allocation provenance and allocator compatibility.
09.19 Require correct cleanup on normal returns, early exits and supported exception unwinding.
09.20 Require safe cleanup of partially initialized objects.
09.21 Prevent unnecessary heap allocation for value-oriented data.
09.22 Support allocation-free and freestanding execution.
10.01 Require compile-time ownership verification.
10.02 Require compile-time lifetime verification.
10.03 Require borrow checking.
10.04 Require definite initialization analysis.
10.05 Reject unresolved tracked manual allocations.
10.06 Reject provable double releases.
10.07 Reject use after release.
10.08 Reject use after ownership transfer.
10.09 Reject dangling and escaping references.
10.10 Reject incompatible mutable and read-only references.
10.11 Reject invalid allocator usage.
10.12 Reject statically provable buffer overflows and underflows.
10.13 Reject ownership loss through reassignment.
10.14 Reject destruction while conflicting borrows remain active.
10.15 Require safe native-resource ownership contracts.
10.16 Require explicit unsafe boundaries for unrestricted pointer operations.
10.17 Require runtime checks for safety conditions dependent on execution values.
10.18 Prevent optimization from removing required safety guarantees.
10.19 Prohibit suppression of mandatory safety diagnostics.
10.20 Require the interpreter to enforce the same fundamental memory rules as the compiler.
10.21 Define the limitations of verification across foreign code and arbitrary assembly.
11.01 Establish Memory Growth Analysis as a mandatory verification subsystem.
11.02 Distinguish memory leaks from valid but excessive memory retention.
11.03 Analyze repeated allocations inside loops.
11.04 Analyze allocations retained across loop iterations.
11.05 Analyze unbounded collection growth.
11.06 Analyze unbounded arena and region growth.
11.07 Analyze cache growth and missing eviction policies.
11.08 Analyze queue growth and missing backpressure.
11.09 Analyze recursive stack and heap growth.
11.10 Analyze unbounded task and thread creation.
11.11 Analyze increasing numbers of files, sockets and native handles.
11.12 Support interprocedural memory-effect analysis.
11.13 Support verified package-defined memory-effect contracts.
11.14 Support bounded collections and bounded allocation strategies.
11.15 Support symbolic memory-consumption estimates where possible.
11.16 Support project, function, object and scope memory budgets.
11.17 Require runtime enforcement of applicable dynamic memory limits.
11.18 Reject proven prohibited memory growth and unresolved mandatory growth obligations.
11.19 Distinguish intentional bounded growth from uncontrolled growth.
11.20 Distinguish allocation churn from actual memory leaks.
11.21 Distinguish live memory, reserved allocator memory and process memory.
11.22 Support memory-regression testing and allocation diagnostics.
11.23 Define conservative analysis policies for cases that cannot be proven statically.
12.01 Support pointer arithmetic and raw memory addresses.
12.02 Support explicit memory allocation and deallocation.
12.03 Support volatile memory reads and writes.
12.04 Support memory-mapped device access.
12.05 Support explicit object and struct layouts.
12.06 Support configurable alignment, padding and field offsets.
12.07 Support packed structs and bit fields.
12.08 Support endianness control.
12.09 Support native function pointers and callbacks.
12.10 Support target-specific calling conventions.
12.11 Support processor intrinsics and SIMD.
12.12 Support atomic memory operations and memory barriers.
12.13 Support interrupt handling and native startup routines.
12.14 Support custom linker scripts and executable sections.
12.15 Support direct memory access contracts and pinned memory.
12.16 Support operating-system-independent allocation facilities.
12.17 Support freestanding programs without a mandatory hosted runtime.
12.18 Require explicit hardware permissions and unsafe boundaries where applicable.
13.01 Support inline assembly through Asm syntax.
13.02 Keep specialized assembly grammar in the language-extension ecosystem.
13.03 Support external conventional .asm and .s files.
13.04 Support direct execution of compatible assembly through Robix.
13.05 Support standalone assembly compilation through Robixc.
13.06 Support architecture-specific assembly instruction sets.
13.07 Support assembly input and output operand constraints.
13.08 Support register and processor-flag clobber declarations.
13.09 Require assembly memory-effect contracts.
13.10 Require ownership contracts when assembly allocates or releases memory.
13.11 Support register, memory and instruction inspection during debugging.
13.12 Support object emission and disassembly.
13.13 Support foreign-architecture emulation through an appropriate emulator.
13.14 Document the trusted boundary of arbitrary native assembly.
13.15 Keep processor emulation distinct from LLVM code generation.
14.01 Establish LLVM as the native code-generation backend.
14.02 Maintain a Robix-owned typed intermediate representation.
14.03 Preserve ownership and cleanup information before LLVM lowering.
14.04 Require native object-file generation.
14.05 Support static and dynamic native linking.
14.06 Avoid mandatory boxing of primitive values.
14.07 Avoid unnecessary runtime type metadata.
14.08 Prefer static dispatch where dynamic dispatch is unnecessary.
14.09 Support generic specialization.
14.10 Support function inlining and copy elimination.
14.11 Support escape analysis and stack allocation optimization.
14.12 Support safe bounds-check elimination.
14.13 Support link-time and profile-guided optimization.
14.14 Support SIMD and target-specific optimization.
14.15 Support debug, development, release, minimum-size and real-time configurations.
14.16 Require semantics-preserving optimization.
14.17 Keep expensive runtime profiling optional where safety permits.
14.18 Define fair C-performance comparison criteria.
14.19 Prohibit unsupported claims of proven C-equivalent performance.
15.01 Establish Robix as the interpreter executable.
15.02 Establish Robixc as the native compiler executable.
15.03 Require native executables for both tools.
15.04 Require shared lexical and parsing rules.
15.05 Require shared type and semantic verification.
15.06 Require shared ownership and lifetime verification.
15.07 Require shared memory-growth verification.
15.08 Require shared diagnostic representations.
15.09 Support interpreted source-file execution.
15.10 Support an interactive persistent interpreter session.
15.11 Support compiler-level verification without native generation.
15.12 Support native compilation through LLVM.
15.13 Support target-specific native code generation.
15.14 Support interpreted and native debugging.
15.15 Define explicitly permitted tool-specific warnings.
15.16 Require equivalent observable language semantics in interpretation and compilation.
15.17 Prevent duplication of incompatible frontend implementations.
16.01 Establish the Python-like interactive REPL.
16.02 Use > as the primary input prompt.
16.03 Use . as the multiline continuation prompt.
16.04 Use colon-prefixed interactive session commands.
16.05 Support persistent session declarations and imports.
16.06 Require verification before executing completed interactive input.
16.07 Support multiline declarations and incomplete-expression detection.
16.08 Support interactive syntax highlighting.
16.09 Support autocompletion, history and input editing.
16.10 Support interactive variable, type and memory inspection.
16.11 Support cancellation and controlled session reset.
16.12 Adopt the supplied rainbow-colored Robix startup branding.
16.13 Use individually colored Robix and Robixc title letters.
16.14 Use multicolored major separators.
16.15 Use golden-yellow version numbers and cyan platform information.
16.16 Use green primary prompts and violet continuation prompts.
16.17 Use semantic colors consistently for errors, warnings and successes.
16.18 Support automatic, enabled and disabled terminal color modes.
16.19 Support monochrome and machine-readable output without ANSI interference.
17.01 Establish one shared diagnostic engine for both tools.
17.02 Require stable official diagnostic identifiers.
17.03 Distinguish fatal errors, errors, warnings, notes and suggestions.
17.04 Require accurate source filenames, lines, columns and spans.
17.05 Require meaningful diagnostic titles and explanations.
17.06 Report expected and actual values or types where relevant.
17.07 Provide related source locations for multi-location failures.
17.08 Provide actionable corrections wherever reliably established.
17.09 Support syntax-highlighted source excerpts.
17.10 Support source mappings for package-generated syntax.
17.11 Prevent misleading cascading errors.
17.12 Separate programmer errors from internal compiler defects.
17.13 Support runtime call stacks and execution context.
17.14 Support allocation origins and ownership traces.
17.15 Support user-defined typed errors and exceptions.
17.16 Support Result and Option for expected recoverable failures.
17.17 Support exception handling with deterministic cleanup.
17.18 Support fatal safety failures and panic handling.
17.19 Protect sensitive information from automatic diagnostic disclosure.
17.20 Support structured machine-readable diagnostics.
17.21 Allow package-defined namespaced diagnostic identifiers.
17.22 Prevent third-party extensions from suppressing kernel safety errors.
18.01 Establish ExitCode as the preferred hosted application return type.
18.02 Provide standard exit codes through Robix.Core.
18.03 Associate each standard exit code with a numeric value, name and message.
18.04 Support user-defined exit-code catalogs.
18.05 Support application-specific exit messages.
18.06 Support customization of standard exit-code messages.
18.07 Return the numeric status to the operating system.
18.08 Display the associated exit-code name and message in hosted console applications by default.
18.09 Support multicolored application exit summaries.
18.10 Support configurable execution-time reporting.
18.11 Require Robixc to warn about raw integer application exit codes.
18.12 Do not emit that particular warning in Robix.
18.13 Do not warn about ordinary integer-returning functions.
18.14 Reject invalid return types according to normal type rules.
18.15 Define portable exit-code ranges and reserved values.
18.16 Support platform-specific exit statuses where appropriate.
18.17 Allow exit reporting to be disabled for pipelines and machine-readable applications.
18.18 Provide custom termination handlers for Bedrock and freestanding programs.
19.01 Establish comprehensive professional packages rather than fragmented micro-packages.
19.02 Distinguish packages, namespaces, modules, types and functions.
19.03 Use namespaces to organize related capabilities within broad packages.
19.04 Establish Robix.Core as the foundational package.
19.05 Establish Robix.Language as the comprehensive syntax-extension package.
19.06 Establish Robix.Memory as the memory-management package.
19.07 Define the initial standard package catalog and domain boundaries.
19.08 Permit ordinary developers to create and publish packages.
19.09 Permit user-defined language syntax through .rx packages.
19.10 Permit package-defined attributes, operators and semantic validators.
19.11 Require package-defined memory-effect and ownership contracts.
19.12 Require controlled access to compiler extension APIs.
19.13 Require deterministic and sandboxed compile-time execution.
19.14 Require explicit trust for privileged compiler extensions.
19.15 Prohibit packages from weakening mandatory kernel safety guarantees.
19.16 Require package compatibility and versioning policies.
19.17 Require unused package functionality to avoid unnecessary runtime or binary overhead.
19.18 Require official packages to provide documentation, tests, memory checks and benchmarks.
19.19 Require broad package functionality to remain coherently organized.
20.01 Establish .rxp as the single authoritative project configuration format.
20.02 Support project, package, workspace and toolchain definitions through .rxp.
20.03 Support direct and transitive dependencies.
20.04 Support requested and exact resolved package versions.
20.05 Support package content hashes and integrity verification.
20.06 Support global versioned package installation.
20.07 Preserve Packages/Builtin and Packages/Installed separation.
20.08 Use Packages/Installed/PackageName/Version for installed versions.
20.09 Support multiple installed versions of the same package.
20.10 Support local, private and official package sources.
20.11 Support reproducible dependency restoration without lock files.
20.12 Prohibit silent dependency upgrades during compilation.
20.13 Require atomic and formatting-preserving .rxp updates.
20.14 Support configurable compilation, linking and native outputs.
20.15 Support multiple executables and libraries in a project.
20.16 Support custom build tasks and generated source.
20.17 Support target-specific conditions and build profiles.
20.18 Support incremental compilation and test caching.
20.19 Support parallel dependency-aware build scheduling.
20.20 Keep generated build data disposable.
20.21 Prohibit storing unprotected credentials in project configuration.
21.01 Establish .test.rx as the standard test-source convention.
21.02 Require compiler-level static verification during interpretation.
21.03 Require compiler-level static verification during testing.
21.04 Support testing an individual function.
21.05 Support testing an individual method.
21.06 Support testing an individual class.
21.07 Support testing an individual source file.
21.08 Support executing an individual test file.
21.09 Support testing multiple selected files.
21.10 Support testing individual and multiple directories.
21.11 Support testing the entire source directory.
21.12 Support testing the entire project.
21.13 Support standalone explicit test targets without requiring .rxp.
21.14 Separate verification scope from test selection scope.
21.15 Verify required imported files and packages.
21.16 Do not execute imported dependency tests unless explicitly selected.
21.17 Do not execute unrelated source-file test suites.
21.18 Report dependency warnings and errors at their actual locations.
21.19 Block affected tests when required dependencies fail verification.
21.20 Distinguish static verification success from actual test execution success.
21.21 Distinguish passed, failed, cached, skipped and blocked tests.
21.22 Support test associations with source declarations.
21.23 Require applicable pre-build testing for native compilation.
21.24 Support incremental testing and dependency-based invalidation.
21.25 Support memory, performance, regression and conformance testing.
21.26 Require tests for every newly implemented compiler capability.
21.27 Require interpreter and compiler differential testing.
22.01 Establish Windows X64 and Linux X64 as initial hosted targets.
22.02 Establish Windows ARM64 and Linux ARM64 as planned cross-compilation targets.
22.03 Distinguish host, target, architecture, ABI and build profile.
22.04 Require compatible target linkers, libraries, SDKs and sysroots.
22.05 Support native executable, static library and shared library generation.
22.06 Support raw binary and freestanding outputs.
22.07 Establish Application as a project category.
22.08 Establish Console, Window and Network application kinds.
22.09 Establish Canvas as the minimal project category.
22.10 Establish Bedrock as the low-level project category.
22.11 Establish Kernel, OS, BIOS, Driver, Bootloader and Firmware kinds.
22.12 Defer Window-specific UI implementation where it depends on .rxu.
22.13 Require platform-specific functionality to remain outside the portable kernel.
22.14 Allow projects to select their runtime and allocator requirements.
23.01 Establish verified safe code as the default execution model.
23.02 Require explicit unsafe boundaries for unrestricted native operations.
23.03 Define trusted foreign-function and assembly contracts.
23.04 Separate runtime, build-time and compiler-extension permissions.
23.05 Require sandboxed untrusted compile-time execution.
23.06 Require deterministic compile-time resource limits.
23.07 Prohibit unrestricted default network and filesystem access by syntax extensions.
23.08 Support package integrity verification and signature validation.
23.09 Require explicit authorization for privileged package capabilities.
23.10 Prevent untrusted project tasks from executing silently.
23.11 Require thread-safety and synchronization contracts.
23.12 Require secret redaction in diagnostics and reports.
23.13 Establish vulnerability reporting and security maintenance principles.
24.01 Preserve the agreed installed Robix directory structure.
24.02 Reserve Bin for Robix and Robixc executables.
24.03 Reserve Packages/Builtin for distributed standard packages.
24.04 Reserve Packages/Installed for user-installed packages.
24.05 Reserve Shared for platform and native support files.
24.06 Reserve Library for compiled Robix toolchain libraries.
24.07 Reserve Documentation for language and package documentation.
24.08 Keep initial installation directories consistent across supported hosts.
24.09 Use established native binary and library formats.
24.10 Define target-qualified native artifact naming to avoid collisions.
24.11 Establish content-based build and verification caching principles.
24.12 Require documentation for public APIs and architectural contracts.
24.13 Require positive and negative tests for language features.
24.14 Require memory and resource regression tests.
24.15 Require continuous performance benchmarking.
24.16 Require deterministic and reproducible builds where practical.
24.17 Require versioned language, package and ABI compatibility policies.
24.18 Require all architectural deviations to include a documented reason.
24.19 Keep unimplemented functionality clearly distinguished from completed features.
25.01 Resolve or explicitly record every outstanding foundational design decision.
25.02 Approve the complete language identity and design principles.
25.03 Approve the bootstrap-to-self-hosting strategy.
25.04 Approve the naming conventions and permitted abbreviations.
25.05 Approve the five official file formats and no-lock-file policy.
25.06 Approve the minimal kernel and package separation principles.
25.07 Approve the type, object and procedural programming principles.
25.08 Approve the no-garbage-collection memory architecture.
25.09 Approve the mandatory memory-safety and memory-growth policies.
25.10 Approve the native performance and hardware-control objectives.
25.11 Approve the compiler, interpreter and shared verification architecture.
25.12 Approve the REPL and multicolored terminal identity.
25.13 Approve the error, diagnostic and exit-code architecture.
25.14 Approve the professional package organization principles.
25.15 Approve the project and dependency-management architecture.
25.16 Approve the selective testing and dependency-verification rules.
25.17 Approve the supported platform and project-category objectives.
25.18 Approve the security and trust-boundary principles.
25.19 Confirm that .rxu and .rx3d implementation remains outside the current roadmap.
25.20 Record the approved Phase 1 specification as the authoritative foundation for Phase 2.

## Phase 2

01.01 Select EBNF (Extended Backus–Naur Form) as the primary grammar notation.
01.02 Define the EBNF notation used throughout the Robix specification.
01.03 Establish consistent grammar-production naming conventions.
01.04 Define terminals, nonterminals, alternatives, repetitions and optional productions.
01.05 Separate lexical grammar from syntactic grammar.
01.06 Separate syntactic validity from semantic validity.
01.07 Separate kernel grammar from package-defined grammar.
01.08 Define how contextual keywords are represented in grammar productions.
01.09 Define grammar entry points for .rx source files.
01.10 Define grammar entry points for .test.rx source files.
01.11 Define the bootstrap grammar for .rxp configuration files.
01.12 Define grammar entry points for interactive statements and expressions.
01.13 Define grammar-version compatibility requirements.
01.14 Assign stable identifiers to major grammar and semantic rules.
01.15 Provide valid and invalid examples for every grammar production.
01.16 Maintain one authoritative specification for both bootstrap and self-hosted implementations.
02.01 Establish UTF-8 as the proposed canonical source encoding.
02.02 Define whether a UTF-8 byte-order mark is accepted.
02.03 Define invalid source encoding diagnostics.
02.04 Define supported Unicode scalar values.
02.05 Define permitted ASCII and Unicode identifier characters.
02.06 Define Unicode normalization rules for identifiers.
02.07 Define handling of visually confusable identifiers.
02.08 Define handling of invisible and bidirectional control characters.
02.09 Support Windows CRLF and Linux LF line endings.
02.10 Define treatment of isolated carriage returns.
02.11 Define whitespace characters and tab handling.
02.12 Define source-file end-of-file behaviour.
02.13 Define whether a trailing newline is required.
02.14 Define source offsets, character positions and display columns independently.
02.15 Establish one-based diagnostic line and column numbering.
02.16 Define diagnostic highlighting for tabs, Unicode and multibyte characters.
03.01 Define Identifier tokens.
03.02 Define ReservedKeyword tokens.
03.03 Define contextual keyword recognition.
03.04 Define IntegerLiteral tokens.
03.05 Define FloatingPointLiteral tokens.
03.06 Define StringLiteral tokens.
03.07 Define CharacterLiteral tokens.
03.08 Define generic Operator tokens.
03.09 Define opening and closing parenthesis tokens.
03.10 Define opening and closing bracket tokens.
03.11 Define opening and closing brace tokens.
03.12 Define comma, colon, semicolon and dot tokens.
03.13 Define attribute marker tokens.
03.14 Define interpolation-related token representation.
03.15 Define comment and whitespace trivia.
03.16 Define invalid and unknown token representation.
03.17 Define EndOfFile tokens.
03.18 Define maximal-munch tokenization rules.
03.19 Define how adjacent operators are separated.
03.20 Prevent package-defined keywords from requiring new hardcoded lexer token kinds.
03.21 Define lexical recovery after invalid characters or malformed literals.
04.01 Define the formal grammar for valid identifiers.
04.02 Define permitted identifier starting characters.
04.03 Define permitted identifier continuation characters.
04.04 Define whether Unicode identifiers are enabled by default.
04.05 Require case-sensitive identifiers.
04.06 Require camelCase variables, parameters and fields.
04.07 Require UPPER_SNAKE_CASE constants.
04.08 Require PascalCase types, functions, methods and properties.
04.09 Require PascalCase generic parameter names.
04.10 Require PascalCase packages and namespaces.
04.11 Define permitted acronyms and recognized technical abbreviations.
04.12 Define handling of consecutive uppercase letters.
04.13 Define handling of digits inside identifiers.
04.14 Define underscore usage in constants.
04.15 Define whether a standalone underscore represents a discarded value.
04.16 Define naming rules for compiler-generated identifiers.
04.17 Define exemptions for foreign symbols and assembly identifiers.
04.18 Define whether escaped identifiers are supported.
04.19 Prevent ordinary declarations from conflicting with reserved keywords.
04.20 Define naming diagnostics and suggested corrections.
05.01 Define Package.
05.02 Define Import.
05.03 Define Class.
05.04 Define Struct.
05.05 Define Interface.
05.06 Define Type.
05.07 Define Function.
05.08 Define Constructor.
05.09 Define Destructor.
05.10 Define Var.
05.11 Define Const.
05.12 Define This.
05.13 Define Base.
05.14 Define If.
05.15 Define Else.
05.16 Define While.
05.17 Define Return.
05.18 Define Break.
05.19 Define Continue.
05.20 Define True.
05.21 Define False.
05.22 Define Null.
05.23 Define Is.
05.24 Define As.
05.25 Define Unsafe.
05.26 Define Syntax.
05.27 Review every proposed reserved keyword for necessity.
05.28 Remove reserved keywords that can safely become contextual or package-provided.
05.29 Define diagnostics for incorrectly capitalized reserved keywords.
05.30 Publish the authoritative reserved keyword registry.
08.01 Define single-line comments using //.
08.02 Define multiline comments using /\* and \*/.
08.03 Decide whether nested multiline comments are supported.
08.04 Define documentation-comment syntax if supported.
08.05 Define how comments interact with token separation.
08.06 Ensure comments inside strings are treated as string content.
08.07 Ensure delimiters inside comments do not affect block parsing.
08.08 Define unterminated comment diagnostics.
08.09 Define preservation of comments in syntax trees or trivia.
08.10 Define preservation of comments during formatting.
08.11 Define the relationship between documentation comments and Explain syntax.
08.12 Keep documentation-specific grammar outside the minimal kernel where possible.
09.01 Define decimal integer literals.
09.02 Define hexadecimal integer literals.
09.03 Define binary integer literals.
09.04 Define octal integer literals if supported.
09.05 Define numeric digit separators.
09.06 Define invalid separator placement.
09.07 Define leading-zero behaviour.
09.08 Define integer literal type inference.
09.09 Define contextual integer literal typing.
09.10 Define explicitly typed integer literal notation if supported.
09.11 Define signed literal handling through unary operators.
09.12 Define overflow diagnostics for out-of-range literals.
09.13 Define integer literal behaviour inside constant expressions.
09.14 Define floating-point decimal notation.
09.15 Define scientific exponent notation.
09.16 Define Float32 and Float64 contextual typing.
09.17 Define default floating-point literal types.
09.18 Define hexadecimal floating-point notation if supported.
09.19 Define floating-point overflow and underflow diagnostics.
09.20 Define representations of infinity and NaN through appropriate APIs.
10.01 Define ordinary quoted string literals.
10.02 Define character literal syntax.
10.03 Define valid escape sequences.
10.04 Define Unicode escape sequences.
10.05 Define hexadecimal escape sequences if supported.
10.06 Define escaped quotation marks and backslashes.
10.07 Define newline, carriage return and tab escapes.
10.08 Define raw string literals if supported.
10.09 Define multiline string literals.
10.10 Define interpolated string syntax.
10.11 Define escaped interpolation delimiters.
10.12 Define nested expressions within interpolated strings.
10.13 Define optional interpolation formatting syntax.
10.14 Define string literal type construction contracts.
10.15 Define whether string literals use immutable static storage.
10.16 Define string concatenation and adjacent literal behaviour.
10.17 Define the distinction between a Unicode scalar and a grapheme.
10.18 Define empty string and Null as different values.
10.19 Define unterminated string and character diagnostics.
10.20 Define invalid character-length diagnostics.
11.01 Define the canonical package declaration syntax.
11.02 Define whether package declarations are optional for standalone programs.
11.03 Define the relationship between source files and package identities.
11.04 Define dotted qualified package names.
11.05 Define package-level scope.
11.06 Define multiple source files belonging to one package.
11.07 Define ordinary package imports.
11.08 Define selective imports.
11.09 Define import aliases.
11.10 Define wildcard imports and their restrictions.
11.11 Define explicit Import Syntax declarations.
11.12 Define selective syntax imports.
11.13 Define import ordering requirements.
11.14 Define the fixed bootstrap grammar used to discover syntax imports.
11.15 Define duplicate import behaviour.
11.16 Define ambiguous imported symbol resolution.
11.17 Define local declarations versus imported symbol precedence.
11.18 Define cyclic package import handling.
11.19 Define unavailable package diagnostics.
11.20 Define package visibility boundaries.
12.01 Define the complete .rx compilation-unit grammar.
12.02 Define permitted top-level declarations.
12.03 Define top-level executable statements.
12.04 Define top-level statement support through the standard language profile.
12.05 Define package-level variables and constants.
12.06 Define package-level functions.
12.07 Define package-level types.
12.08 Define source-file initialization ordering.
12.09 Define initialization across multiple source files.
12.10 Define package initialization and shutdown requirements.
12.11 Define forward declaration behaviour.
12.12 Define declaration visibility across source files.
12.13 Define duplicate symbol handling across compilation units.
12.14 Define whether multiple public types may appear in one source file.
12.15 Define treatment of empty source files.
12.16 Define explicit exclusion of .test.rx files from production artifacts.
12.17 Define source classification and unsupported file-format diagnostics.
13.01 Define Var declarations with explicit types.
13.02 Define Var declarations with inferred types.
13.03 Finalize default Var mutability.
13.04 Define Mut Var declarations if immutable bindings remain the default.
13.05 Define assignment and reassignment semantics.
13.06 Define definite initialization requirements.
13.07 Define declarations without immediate initialization.
13.08 Define initialization of immutable fields through constructors.
13.09 Define default initialization policy.
13.10 Define multiple variable declarations if supported.
13.11 Define variable scope and shadowing.
13.12 Define Const declarations.
13.13 Define constant type inference.
13.14 Define compile-time constant evaluation requirements.
13.15 Define constant initialization using compile-time functions.
13.16 Define invalid constant modification diagnostics.
13.17 Define binding mutability separately from object mutability.
13.18 Define destructuring declarations through language packages.
13.19 Define discarded values and their ownership implications.
13.20 Define variable declaration diagnostics and corrections.
14.01 Define named type expressions.
14.02 Define qualified type expressions.
14.03 Define generic type expressions.
14.04 Define function type expressions.
14.05 Define nullable type expressions.
14.06 Define reference type expressions.
14.07 Define mutable reference type expressions.
14.08 Define pointer type expressions.
14.09 Define fixed-size array types.
14.10 Define tuple types through the applicable language package.
14.11 Define type aliases.
14.12 Define distinct nominal types through structs or other approved constructs.
14.13 Define type annotations in declarations.
14.14 Define type expressions inside generic constraints.
14.15 Define parenthesized type expressions where necessary.
14.16 Define parsing of nested generic closing brackets.
14.17 Resolve ambiguity between generic arguments and comparison operators.
14.18 Define invalid and unresolved type diagnostics.
15.01 Finalize the width of Int and UInt.
15.02 Define Int8, Int16, Int32, Int64 and supported larger integer types.
15.03 Define UInt8, UInt16, UInt32, UInt64 and supported larger integer types.
15.04 Define ISize and USize target-dependent representations.
15.05 Define Bool representation and valid values.
15.06 Define Char as the agreed character representation.
15.07 Define Float16, Float32 and Float64 support requirements.
15.08 Define supported extended floating-point representations.
15.09 Define Void semantics.
15.10 Define Never semantics.
15.11 Define the foundational Object abstraction.
15.12 Define String and StringView contracts.
15.13 Define signed integer representation.
15.14 Define integer minimum and maximum values.
15.15 Define platform-independent versus target-dependent type properties.
15.16 Define primitive size and alignment requirements.
15.17 Define unboxed primitive method invocation.
15.18 Define the boundary between intrinsic representations and Robix.Core declarations.
16.01 Define literal expressions.
16.02 Define identifier expressions.
16.03 Define parenthesized expressions.
16.04 Define unary expressions.
16.05 Define binary expressions.
16.06 Define assignment expressions or assignment statements.
16.07 Define compound assignment.
16.08 Define member-access expressions.
16.09 Define function-call expressions.
16.10 Define method-call expressions.
16.11 Define index-access expressions.
16.12 Define constructor-call expressions.
16.13 Define type-cast expressions.
16.14 Define type-test expressions.
16.15 Define anonymous function expressions.
16.16 Define lambda expressions.
16.17 Define conditional expressions if supported.
16.18 Define expression result typing.
16.19 Define operand evaluation order.
16.20 Define function argument evaluation order.
16.21 Define assignment target and value evaluation order.
16.22 Define temporary object lifetimes.
16.23 Define short-circuit evaluation.
16.24 Define expression side-effect ordering.
16.25 Define when unused expression results are permitted.
17.01 Define precedence for member access, indexing and function calls.
17.02 Define precedence for postfix operations.
17.03 Define precedence for unary operations.
17.04 Define precedence for multiplication, division and remainder.
17.05 Define precedence for addition and subtraction.
17.06 Define precedence for shift operations.
17.07 Define precedence for relational comparisons.
17.08 Define precedence for equality comparisons.
17.09 Define precedence for bitwise AND, XOR and OR.
17.10 Define precedence for logical AND and OR.
17.11 Define precedence for null-coalescing operations.
17.12 Define precedence for conditional expressions if supported.
17.13 Define precedence for assignment and compound assignment.
17.14 Define precedence for type testing and casting.
17.15 Define left-associative operators.
17.16 Define right-associative operators.
17.17 Define non-associative operators.
17.18 Define whether chained comparisons are supported.
17.19 Define restrictions on ambiguous operator combinations.
17.20 Define precedence registration for package-provided operators.
17.21 Define conflicts between custom operators and existing operators.
17.22 Publish one authoritative operator-precedence table.
18.01 Define integer addition, subtraction and multiplication.
18.02 Define signed and unsigned division.
18.03 Define remainder behaviour for negative operands.
18.04 Define division-by-zero handling.
18.05 Finalize checked arithmetic as the default or approve an alternative.
18.06 Define explicitly wrapping arithmetic.
18.07 Define saturating arithmetic.
18.08 Define integer overflow and underflow handling.
18.09 Define invalid shift-count behaviour.
18.10 Define signed and unsigned bit shifts.
18.11 Define integer bitwise operations.
18.12 Define floating-point arithmetic semantics.
18.13 Define floating-point rounding expectations.
18.14 Define NaN comparison behaviour.
18.15 Define positive and negative infinity behaviour.
18.16 Define signed floating-point zero behaviour.
18.17 Define numeric promotion rules.
18.18 Define mixed signed and unsigned arithmetic restrictions.
18.19 Define implicit widening conversion rules.
18.20 Define explicit narrowing conversion rules.
18.21 Define constant arithmetic evaluation consistency.
18.22 Define restrictions on optimization that changes numerical semantics.
19.01 Define value equality.
19.02 Define object identity.
19.03 Define reference equality.
19.04 Define structural equality for supported value types.
19.05 Define custom equality contracts.
19.06 Define hashing consistency with equality.
19.07 Define comparison contracts.
19.08 Define ordering of numeric and textual values.
19.09 Define the Is type-test operator.
19.10 Define the As conversion operator.
19.11 Define checked type conversions.
19.12 Define failed conversion behaviour.
19.13 Define user-defined conversion contracts.
19.14 Define nullable value conversions.
19.15 Define interface and class reference conversions.
19.16 Define pointer conversion restrictions.
19.17 Prohibit accidental unsafe implicit conversions.
19.18 Define conversion-related warnings and errors.
20.01 Define statement grammar.
20.02 Define block grammar using braces.
20.03 Finalize mandatory statement terminators in source files.
20.04 Define expression statements.
20.05 Define declaration statements.
20.06 Define assignment statements.
20.07 Define nested lexical scopes.
20.08 Define scope entry and exit.
20.09 Define name visibility within nested blocks.
20.10 Define object lifetime boundaries within blocks.
20.11 Define temporary value destruction.
20.12 Define empty blocks.
20.13 Define empty statements if permitted.
20.14 Define unreachable statements.
20.15 Define cleanup on every supported scope-exit path.
20.16 Define parser recovery boundaries between statements.
20.17 Define diagnostics for missing braces and terminators.
21.01 Define If condition grammar.
21.02 Define Else branches.
21.03 Define Else If chains.
21.04 Define Boolean condition requirements.
21.05 Define whether condition parentheses are optional.
21.06 Require braces for conditional bodies.
21.07 Define While loop grammar.
21.08 Define loop-condition evaluation order.
21.09 Define Break semantics.
21.10 Define Continue semantics.
21.11 Define nested loop control flow.
21.12 Define whether labeled loop exits are supported.
21.13 Define Return statements.
21.14 Define Return without a value.
21.15 Define mandatory return-path verification.
21.16 Define unreachable-code diagnostics.
21.17 Define For iteration as package syntax.
21.18 Define numeric range iteration.
21.19 Define inclusive and exclusive range notation.
21.20 Define Repeat syntax and single evaluation of its count.
21.21 Define infinite Loop syntax.
21.22 Define post-condition Do While syntax.
21.23 Define conventional counted-loop syntax if retained.
21.24 Specify correct cleanup during loop iteration exits.
21.25 Specify package loop lowering without changing Break or Continue behaviour.
22.01 Define named Function declarations.
22.02 Define parameter-list grammar.
22.03 Define parameter type annotations.
22.04 Define explicit return-type notation using ->.
22.05 Define expression-bodied functions using =>.
22.06 Define Void-returning functions.
22.07 Define parameter mutability.
22.08 Define ownership-transfer parameters.
22.09 Define borrowed-reference parameters.
22.10 Define mutable-reference parameters.
22.11 Define default parameter values.
22.12 Define named arguments.
22.13 Define positional arguments.
22.14 Define positional and named argument mixing.
22.15 Define variadic parameters.
22.16 Define variadic argument expansion.
22.17 Define function visibility modifiers.
22.18 Define function overloading.
22.19 Prohibit overloads distinguishable only by return type.
22.20 Define overload-resolution priority.
22.21 Define recursive and mutually recursive functions.
22.22 Define missing return diagnostics.
22.23 Define invalid arguments and ambiguous invocation diagnostics.
22.24 Define function attributes and semantic contracts.
23.01 Define anonymous Function expressions.
23.02 Define lambda expression grammar.
23.03 Define lambda parameter type inference.
23.04 Define lambda return-type inference.
23.05 Define expression-bodied lambdas.
23.06 Define block-bodied lambdas.
23.07 Define function type signatures.
23.08 Define higher-order function invocation.
23.09 Define closure capture semantics.
23.10 Define capture by value.
23.11 Define capture by ownership transfer.
23.12 Define capture by borrowed reference.
23.13 Define mutable captured state.
23.14 Define escaping closure restrictions.
23.15 Define closure lifetime and destruction.
23.16 Define closure allocation requirements.
23.17 Define conversion to compatible function pointers.
23.18 Define restrictions on capturing non-transferable resources.
23.19 Define thread-safe closure transfer contracts.
24.01 Define Class declarations.
24.02 Define class names and qualified type identities.
24.03 Define class bodies.
24.04 Define class visibility.
24.05 Define class instance fields.
24.06 Define mutable and immutable fields.
24.07 Define class constants.
24.08 Define class properties.
24.09 Define instance methods.
24.10 Define static methods.
24.11 Define static fields and properties.
24.12 Define nested types if supported.
24.13 Define constructor declarations.
24.14 Define destructor declarations.
24.15 Define class attributes.
24.16 Define generic class declarations.
24.17 Define class inheritance syntax.
24.18 Define interface implementation syntax.
24.19 Define abstract class declarations.
24.20 Define sealed class declarations.
24.21 Define partial classes if supported.
24.22 Define default class-member visibility.
24.23 Define class object construction grammar.
25.01 Define object allocation and construction as distinct operations.
25.02 Define constructor invocation without a mandatory New keyword.
25.03 Define constructor overload resolution.
25.04 Define default constructors.
25.05 Define constructor delegation through This.
25.06 Define base constructor initialization through Base.
25.07 Define base and derived field initialization order.
25.08 Define immutable field initialization during construction.
25.09 Define automatic property initialization.
25.10 Define partially initialized object tracking.
25.11 Define constructor failure behaviour.
25.12 Define recursive constructor delegation restrictions.
25.13 Define Destructor grammar.
25.14 Define destructor invocation timing.
25.15 Define derived-to-base destruction order.
25.16 Define owned field destruction order.
25.17 Define object backing-memory release.
25.18 Prevent double destruction.
25.19 Define destructor exception restrictions.
25.20 Define deterministic destruction during ownership transfer.
25.21 Define destruction during supported exception unwinding.
25.22 Define cleanup behaviour for automatic and manual objects.
26.01 Define Struct declarations.
26.02 Define struct fields, methods and properties.
26.03 Define struct constructors.
26.04 Define struct destructors where required.
26.05 Define struct value semantics.
26.06 Define implicit and explicit struct copying.
26.07 Define move-only struct behaviour.
26.08 Define struct ownership of heap resources.
26.09 Define mutable struct access.
26.10 Define nested struct layouts.
26.11 Define struct alignment and padding.
26.12 Define packed struct representation.
26.13 Define explicit field offsets.
26.14 Define struct interface implementation.
26.15 Define restrictions on class inheritance for structs.
26.16 Define default struct visibility.
26.17 Define struct equality contracts.
26.18 Define zero-sized structs if supported.
26.19 Define ABI-compatible struct representation.
26.20 Define recursive struct-layout restrictions.
27.01 Define Interface declarations.
27.02 Define interface methods.
27.03 Define interface properties.
27.04 Define generic interfaces.
27.05 Define interface inheritance.
27.06 Define interface member visibility.
27.07 Define default interface implementations if supported.
27.08 Define explicit interface implementation.
27.09 Define single class inheritance.
27.10 Define multiple interface implementation.
27.11 Define Abstract members.
27.12 Define Virtual methods.
27.13 Define Override methods.
27.14 Define Sealed classes and overrides.
27.15 Define static versus dynamic method dispatch.
27.16 Define Base member access.
27.17 Define This member access.
27.18 Define method hiding and overriding distinctions.
27.19 Define compatible override signatures.
27.20 Define covariant return types where supported.
27.21 Define inherited visibility restrictions.
27.22 Define abstract class instantiation errors.
27.23 Define missing interface implementation errors.
27.24 Define inheritance-cycle diagnostics.
27.25 Define conflicting interface implementation resolution.
27.26 Define object slicing restrictions and value/reference distinctions.
28.01 Define Property declarations.
28.02 Define Get accessors.
28.03 Define Set accessors.
28.04 Define automatic properties.
28.05 Define computed properties.
28.06 Define read-only properties.
28.07 Define write-only properties if supported.
28.08 Define accessor visibility.
28.09 Define constructor initialization of read-only properties.
28.10 Define property overriding.
28.11 Define static properties.
28.12 Define interface properties.
28.13 Define property getter evaluation order.
28.14 Define property setter argument semantics.
28.15 Define assignment through properties.
28.16 Define compound assignment through properties.
28.17 Define indexer contracts.
28.18 Define borrowed references returned from properties.
28.19 Define property-owned resource lifetime restrictions.
28.20 Define invalid accessor diagnostics.
29.01 Define generic type parameter syntax.
29.02 Define generic function declarations.
29.03 Define generic class declarations.
29.04 Define generic struct declarations.
29.05 Define generic interface declarations.
29.06 Define explicit generic arguments.
29.07 Define inferred generic arguments.
29.08 Define Where constraint clauses.
29.09 Define multiple constraints.
29.10 Define interface constraints.
29.11 Define class and value-type constraints where supported.
29.12 Define constructor constraints if supported.
29.13 Define ownership and copyability constraints.
29.14 Define constant generic parameters.
29.15 Define valid compile-time generic arguments.
29.16 Define generic parameter substitution.
29.17 Define generic type identity.
29.18 Define generic variance rules.
29.19 Define generic specialization semantics.
29.20 Define recursive generic restrictions.
29.21 Define generic overload resolution.
29.22 Define default generic arguments if supported.
29.23 Define lifetime relationships involving generic references.
29.24 Define generic constraints across package boundaries.
29.25 Define invalid generic argument diagnostics.
30.01 Finalize non-nullable types as the default or approve an alternative.
30.02 Define nullable type notation using ?.
30.03 Define the Null literal.
30.04 Define valid Null assignments.
30.05 Define nullable reference representation.
30.06 Define nullable value-type representation.
30.07 Define safe member access using ?.
30.08 Define null coalescing using ??.
30.09 Define null-coalescing assignment if supported.
30.10 Define explicit nullable-to-non-nullable conversions.
30.11 Define Null checking through conditions.
30.12 Define flow-sensitive nullability analysis.
30.13 Define Is-based type narrowing.
30.14 Define nullability across function boundaries.
30.15 Define nullable property and field initialization.
30.16 Define the relationship between nullable types and Option.
30.17 Define ownership and destruction of nullable owned values.
30.18 Define invalid null dereference diagnostics.
30.19 Define uninitialized values as distinct from Null.
