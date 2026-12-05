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
06.01 Define Public.
06.02 Define Private.
06.03 Define Protected.
06.04 Define Internal.
06.05 Define Static.
06.06 Define Mut.
06.07 Define Abstract.
06.08 Define Virtual.
06.09 Define Override.
06.10 Define Sealed.
06.11 Define Partial if supported.
06.12 Define Property.
06.13 Define Get.
06.14 Define Set.
06.15 Define Where.
06.16 Define Operator.
06.17 Define Variadic.
06.18 Define Extern bootstrap recognition where required.
06.19 Define valid grammatical positions for each contextual keyword.
06.20 Define permitted modifier combinations.
06.21 Define modifier ordering rules.
06.22 Define duplicate modifier diagnostics.
06.23 Define conflicting modifier diagnostics.
06.24 Define contextual keyword use outside its grammatical position.
07.01 Assign For and In to Robix.Language.ControlFlow.
07.02 Assign Repeat, Loop and Do to Robix.Language.ControlFlow.
07.03 Assign Match, Case and Default to Robix.Language.Patterns.
07.04 Assign Enum, Record and Union to Robix.Language.DataTypes.
07.05 Assign collection literals and comprehensions to Robix.Language.Collections.
07.06 Assign Try, Catch, Finally and Throw to Robix.Language.Exceptions.
07.07 Assign Using and Defer to Robix.Language.Resources.
07.08 Assign Async and Await to Robix.Language.Async.
07.09 Assign Iterator and Yield to Robix.Language.Iteration.
07.10 Assign Requires, Ensures and Invariant to Robix.Language.Contracts.
07.11 Assign Extension declarations to Robix.Language.Extensions.
07.12 Assign Explain to Robix.Language.Documentation.
07.13 Assign Test and Expect to Robix.Language.Testing.
07.14 Assign CompileTime and quotation syntax to Robix.Language.Metaprogramming.
07.15 Assign Asm to Robix.Language.Assembly.
07.16 Assign extended native interoperability syntax to Robix.Language.Interop.
07.17 Define how language profiles activate syntax namespaces.
07.18 Define explicit syntax import requirements.
07.19 Define diagnostics for using unavailable package syntax.
07.20 Define package syntax version compatibility.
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
31.01 Define the formal concept of an owner.
31.02 Define exclusive ownership as the proposed default.
31.03 Define Owned\<ElementType> semantics.
31.04 Define manual ownership semantics.
31.05 Define Move operations.
31.06 Define ownership transfer through assignment.
31.07 Define ownership transfer through function arguments.
31.08 Define ownership transfer through return values.
31.09 Define ownership transfer into object fields.
31.11 Define copied values versus moved values.
31.13 Define read-only Ref\<ElementType> semantics.
31.14 Define Mut Ref\<ElementType> semantics.
31.15 Define multiple simultaneous read-only references.
31.16 Define exclusive mutable borrowing.
31.18 Define borrowing individual fields.
31.19 Define partial ownership moves.
31.20 Define conditional ownership states.
31.21 Define ownership state merging across branches.
31.22 Define ownership state verification across loops.
31.23 Define references returned from functions.
31.24 Define borrowed references stored in objects.
31.25 Define lifetime relationships across package boundaries.
31.26 Define pinning and non-movable storage.
31.27 Define invalid ownership and borrowing diagnostics.
32.01 Define automatic stack storage.
32.02 Define automatic heap ownership.
32.03 Define static storage duration.
32.04 Define deterministic automatic cleanup.
32.05 Define manual allocation contracts.
32.06 Define manual release contracts.
32.07 Define tracked allocation identities.
32.08 Define allocation provenance.
32.09 Define allocator compatibility requirements.
32.10 Define allocation-size and alignment semantics.
32.11 Define allocation failure behaviour.
32.12 Define ownership adoption from manual storage.
32.13 Define detachment into manual ownership.
32.14 Define arena and region lifetimes.
32.15 Define memory pool ownership.
32.16 Define custom allocator contracts.
32.17 Define optional reference-counted Shared ownership.
32.18 Define Weak reference behaviour.
32.19 Define reference-cycle restrictions.
32.20 Define resource ownership beyond ordinary memory.
32.21 Define deterministic cleanup on early function returns.
32.22 Define cleanup on Break and Continue.
32.23 Define cleanup during supported exception unwinding.
32.24 Prohibit silently losing tracked allocation obligations.
33.01 Define allocation obligations in the semantic model.
33.02 Define initialized, uninitialized, moved and released ownership states.
33.03 Define active borrowing restrictions separately from ownership state.
33.04 Define conditions for a valid allocation release.
33.05 Define conditions for a valid ownership transfer.
33.06 Define use-after-release rejection.
33.07 Define use-after-move rejection.
33.08 Define double-release rejection.
33.09 Define dangling-reference rejection.
33.10 Define escaping-reference rejection.
33.11 Define invalid allocator rejection.
33.12 Define ownership-loss rejection.
33.13 Define invalid mutable-access rejection.
33.14 Define destruction-while-borrowed rejection.
33.15 Define statically provable out-of-bounds rejection.
33.17 Define runtime checks for dynamic bounds.
33.18 Define conservative rejection of unresolved mandatory ownership obligations.
33.19 Define trusted native boundary assumptions.
33.20 Define memory verification behaviour for unreachable code.
33.21 Define memory verification behaviour for partially constructed objects.
33.22 Define diagnostic evidence required for ownership violations.
33.23 Define which guarantees cannot be established for arbitrary unsafe code.
34.01 Define live allocated memory.
34.02 Define reserved allocator memory.
34.04 Define retained memory across execution boundaries.
34.05 Define allocation churn.
34.06 Define definite memory leaks.
34.07 Define potentially unbounded memory growth.
34.08 Define intentional bounded memory growth.
34.09 Define loop-level allocation and release effects.
34.12 Define collection capacity and retained element counts.
34.14 Define arena reset and destruction effects.
34.15 Define cache eviction and capacity contracts.
34.16 Define queue capacity and backpressure contracts.
34.17 Define recursion and stack-growth bounds.
34.18 Define task, thread and native-resource growth contracts.
34.19 Define function-level memory-effect summaries.
34.20 Define interprocedural memory-effect composition.
34.21 Define project, function, object and scoped memory budgets.
34.22 Define allocation-free function contracts.
34.23 Define runtime budget enforcement when static proof is unavailable.
34.24 Define unresolved growth obligation diagnostics.
34.27 Document the limits of static termination and memory-complexity analysis.
35.02 Define raw pointer construction.
35.03 Define pointer dereferencing semantics.
35.04 Define pointer arithmetic.
35.05 Define pointer-to-integer and integer-to-pointer conversions.
35.06 Define pointer nullability.
35.07 Define pointer provenance restrictions.
35.08 Define aligned and unaligned memory operations.
35.09 Define volatile memory access.
35.10 Define atomic memory access contracts.
35.11 Define Unsafe block grammar.
35.13 Define operations requiring an unsafe boundary.
35.14 Define which ordinary safety rules remain active inside Unsafe.
35.15 Define packed and sequential layout contracts.
35.16 Define explicit field offsets.
35.19 Define memory-mapped hardware contracts.
35.20 Define unsupported hardware-operation diagnostics.
35.21 Define freestanding restrictions and target-dependent semantics.
36.01 Define Enum syntax through Robix.Language.DataTypes.
36.02 Define enumeration underlying integer types.
36.03 Define explicit enumeration member values.
36.04 Define enumeration member naming.
36.05 Define duplicate enumeration value behaviour.
37.05 Define collection literal contextual typing.
37.06 Define nested collection literals.
37.07 Define collection construction contracts.
37.08 Define collection indexing semantics.
37.09 Define collection element assignment.
37.10 Define fixed-size array initialization.
37.11 Define exclusive range notation using ... or the approved canonical notation.
37.12 Define inclusive range notation.
37.14 Define range iteration bounds.
37.15 Define range overflow behaviour.
37.25 Define collection memory-effect contracts.
38.02 Define Result success and failure representations.
38.03 Define Option presence and absence representations.
38.11 Define Throw syntax.
38.12 Define Try blocks.
38.13 Define typed Catch clauses.
38.14 Define catch ordering and matching.
38.16 Define exception propagation.
38.17 Define exception rethrow semantics.
38.18 Define exception ownership and destruction.
38.19 Define cleanup during exception unwinding.
38.20 Define unhandled exception behaviour.
38.21 Define Panic semantics for fatal failures.
38.22 Define non-returning execution through Never.
38.23 Define conditions under which execution cannot safely continue.
38.24 Define exception-disabled freestanding behaviour.
38.25 Define package-specific error and exception contracts.
39.03 Define Using blocks.
39.04 Define resource ownership during Using.
39.05 Define cleanup on normal Using completion.
39.06 Define cleanup on Return, Break and Continue.
39.07 Define cleanup during supported exceptions.
40.13 Define atomic operations.
40.14 Define supported atomic memory-ordering concepts.
40.15 Define synchronization visibility guarantees.
41.16 Define compile-time assertion semantics.
41.18 Define permitted compile-time operations.
41.19 Define compile-time recursion and execution limits.
41.20 Define deterministic compile-time evaluation.
41.22 Define compile-time sandbox permissions.
41.23 Define compile-time failure diagnostics.
42.01 Define the minimal Syntax declaration bootstrap grammar.
42.02 Define extension names and identities.
42.03 Define declaration syntax extensions.
42.04 Define statement syntax extensions.
42.05 Define expression syntax extensions.
42.19 Define expansion order.
42.20 Define nested extension expansion.
42.21 Define recursive expansion limits.
42.22 Define grammar conflict detection.
42.23 Define extension precedence and associativity.
42.24 Define semantic validation hooks.
42.25 Define access restrictions for compiler APIs.
42.26 Define mandatory verification of expanded code.
42.27 Define generated-source mapping.
42.28 Define extension-defined diagnostic identifiers.
42.29 Define deterministic extension loading.
42.30 Define extension-version compatibility.
43.01 Define Extern declarations.
43.02 Define external function signatures.
43.06 Define native function pointers.
43.07 Define compatible native argument and return representations.
43.09 Define foreign allocation and release contracts.
43.11 Define architecture selection.
43.12 Define assembly instruction representation.
43.13 Define input operands.
43.14 Define output operands.
43.15 Define register constraints.
43.16 Define clobbered registers.
43.17 Define processor-flag effects.
43.18 Define assembly memory effects.
43.19 Define assembly ownership effects.
43.20 Define volatile assembly semantics.
43.22 Define external assembly file associations.
43.25 Define trusted assembly boundaries and diagnostics.
44.01 Define procedural Main entry-point signatures.
44.03 Define top-level executable program entry-point lowering.
44.05 Define ExitCode-returning application entry points.
44.06 Define raw Int-returning application entry points.
44.07 Define the compiler-only warning for raw integer application exit codes.
44.08 Exclude that warning from interpreter verification.
44.09 Exclude ordinary integer-returning functions from the warning.
44.10 Define ExitCode type checking.
44.11 Define ExitCode.Code, Name and Message contracts.
44.12 Define built-in ExitCode values in Robix.Core.
44.13 Define custom exit-code catalogs.
44.14 Define custom exit-message behaviour.
44.15 Define portable exit-code range validation.
44.16 Define application entry-point ambiguity diagnostics.
44.17 Define deterministic cleanup before normal termination.
44.18 Define exit-code message rendering contracts.
44.19 Define the numeric exit status returned to the operating system.
44.20 Define termination behaviour for unhandled exceptions and panic.
44.21 Define freestanding entry points without mandatory hosted exit reporting.
45.01 Define .test.rx compilation units.
45.02 Define ordinary Robix declarations inside test files.
45.04 Define test suite identities.
45.06 Define test association with functions, methods and classes.
45.07 Define explicit source-file test associations.
45.11 Define equality and comparison assertions.
45.16 Define memory-growth test contracts.
45.20 Define conditional test skipping.
45.21 Define test isolation requirements.
45.22 Define test timeout semantics.
45.23 Define selected versus unselected test execution.
45.24 Define required dependency verification without independent dependency test execution.
45.25 Define the distinction between verified source and tested behaviour.
45.26 Define prohibition of test-source inclusion in production executables.
46.01 Define the minimal .rxp configuration grammar required by the bootstrap.
46.02 Define Project declarations.
46.03 Define Package declarations.
46.04 Define project and package name syntax.
46.06 Define Category and Kind properties.
46.08 Define entry-point configuration.
46.09 Define dependency declarations.
46.10 Define requested package versions.
46.11 Define resolved dependency records.
46.12 Define package integrity fields.
46.13 Define basic target selection.
46.14 Define basic compilation configuration.
46.15 Define basic output configuration.
46.16 Define declarative property values.
46.17 Define nested configuration blocks.
46.18 Define duplicate and unknown property diagnostics.
46.19 Define deterministic configuration parsing.
46.20 Prohibit ordinary project parsing from executing arbitrary source code.
46.21 Keep all authoritative dependency information inside .rxp.
47.01 Define the REPL statement entry point.
47.02 Define the REPL expression entry point.
47.03 Define automatic expression-result display.
47.05 Define interactive declaration persistence.
47.06 Define whether semicolons may be omitted for complete interactive expressions.
47.07 Define incomplete-input detection.
47.08 Define incomplete braces, parentheses and brackets.
47.09 Define incomplete strings and multiline comments.
47.11 Define the primary > prompt.
47.12 Define the continuation . prompt.
47.13 Define colon-prefixed session command grammar.
47.14 Define session command argument parsing.
47.15 Define cancellation of incomplete input.
47.16 Define verification before committing new declarations.
47.17 Define failed-declaration rollback.
48.01 Define the order of lexical and syntactic verification.
48.02 Define bootstrap import resolution before extension parsing.
48.03 Define syntax extension registration.
48.04 Define syntax expansion.
48.05 Define declaration collection.
48.06 Define symbol binding.
48.07 Define type resolution.
48.08 Define generic constraint verification.
48.09 Define overload resolution.
48.10 Define definite initialization analysis.
48.11 Define control-flow graph construction.
48.12 Define ownership and borrowing analysis.
48.13 Define lifetime analysis.
48.14 Define memory-effect analysis.
48.15 Define memory-growth analysis.
48.16 Define resource verification.
48.18 Define package-provided semantic validation.
48.19 Define compiler-only versus shared warning policies.
48.20 Define typed intermediate representation acceptance requirements.
48.21 Prevent unverified syntax expansions from reaching execution.
49.01 Define lexical error classifications.
49.02 Define malformed literal diagnostics.
49.03 Define unexpected-token diagnostics.
49.04 Define missing-token diagnostics.
49.05 Define invalid declaration diagnostics.
49.06 Define naming-convention diagnostics.
49.07 Define undefined identifier diagnostics.
49.08 Define duplicate declaration diagnostics.
49.09 Define invalid import diagnostics.
49.10 Define type mismatch diagnostics.
49.11 Define invalid conversion diagnostics.
49.12 Define invalid overload diagnostics.
49.13 Define missing return diagnostics.
49.14 Define invalid inheritance diagnostics.
49.15 Define generic constraint diagnostics.
49.16 Define invalid operator diagnostics.
49.17 Define nullability diagnostics.
49.18 Define ownership and lifetime diagnostics.
49.21 Define extension conflict diagnostics.
49.23 Define suppression of misleading cascading diagnostics.
50.01 Resolve less-than operators versus generic argument opening brackets.
50.02 Resolve greater-than operators versus generic closing brackets.
50.03 Resolve shift operators versus nested generic closing brackets.
50.05 Resolve safe member access versus nullable-type notation.
50.07 Resolve constructor calls versus ordinary function calls.
50.08 Resolve type names versus value names.
50.09 Resolve contextual keywords versus ordinary identifiers.
50.10 Resolve colon usage in type annotations and named arguments.
50.11 Resolve inheritance colons versus constructor delegation colons.
50.12 Resolve collection literals versus index-access expressions.
50.13 Resolve package-defined operator tokenization conflicts.
50.14 Resolve expression termination in the REPL.
50.15 Resolve dangling Else associations.
50.16 Resolve range operators versus member-access dots.
50.17 Resolve string interpolation and nested delimiter ambiguity.
50.18 Resolve generic inference and overload ambiguity.
50.19 Resolve syntax-extension import ordering.
50.21 Document intentionally unsupported or deferred grammar constructs.
51.01 Create a minimal Hello World example.
51.02 Create a procedural function example.
51.03 Create an object-oriented class example.
51.08 Create an automatic memory-management example.
51.09 Create a manual memory-management example.
51.10 Create a mixed automatic and manual ownership example.
51.11 Create a borrowing and lifetime example.
51.12 Create an intentional memory-leak rejection example.
51.13 Create a repeated loop-allocation rejection example.
51.15 Create a bounded-memory correction example.
51.16 Create an exception and deterministic cleanup example.
51.17 Create a custom ExitCode example.
51.18 Create a compiler-only raw integer exit warning example.
51.23 Create a standalone file-testing example.
51.25 Create a .rxp project example without lock files.
51.28 Prepare positive grammar conformance cases.
51.29 Prepare negative grammar and semantic conformance cases.
31.10 Define ownership transfer into collections.
31.12 Define Copyable and Cloneable contracts.
31.17 Define non-lexical borrow lifetimes.
33.16 Define invalid pointer arithmetic diagnostics.
34.03 Define peak memory consumption.
34.10 Define net retained memory per iteration.
34.11 Define symbolic allocation bounds.
34.13 Define nested object memory accounting.
34.25 Define warnings for unnecessary allocation and retention.
34.26 Define growth-analysis exemptions only through explicit verified or trusted contracts.
35.01 Define Ptr\<ElementType> type expressions.
35.12 Define Unsafe function declarations.
35.17 Define alignment attributes.
35.18 Define native address-space support.
36.06 Define bit-flag enumeration contracts if supported.
36.07 Define Record syntax.
36.08 Define record-generated fields and properties.
36.09 Define record equality, hashing and construction.
36.10 Define Union syntax.
36.11 Define tagged union variants.
36.12 Define union payload types.
36.13 Define tagged union representation contracts.
36.14 Define Match statement and expression forms.
36.15 Define Case and Default branches.
36.16 Define literal and range patterns.
36.17 Define type patterns.
36.18 Define destructuring patterns.
36.19 Define guarded patterns using Where.
36.20 Define pattern-bound variable scope.
36.21 Define ownership-aware pattern matching.
36.22 Define move and borrow behaviour during destructuring.
36.23 Define exhaustive pattern verification.
36.24 Define unreachable-pattern diagnostics.
36.25 Define lowering of these constructs into verified kernel representations.
37.01 Define array and list literal grammar.
37.02 Define map literal grammar.
37.03 Define set literal grammar.
37.04 Define empty collection literal type inference.
37.13 Define open-ended ranges if supported.
37.16 Define Iterable and Iterator contracts.
37.17 Define iterator advancement and current-value semantics.
37.18 Define owned, borrowed and mutable iteration.
37.19 Define mutation restrictions during iteration.
37.20 Define collection comprehensions if supported.
37.21 Define lazy iteration contracts.
37.22 Define Iterator and Yield syntax.
37.23 Define generator state and lifetime semantics.
37.24 Define generator cleanup when iteration ends early.
38.01 Define the foundational Error contract in Robix.Core.
38.04 Define Result without a success payload.
38.05 Define explicit error propagation.
38.06 Define the optional ? propagation operator.
38.07 Resolve ambiguity between propagation and nullable-type notation.
38.08 Define discarded Result diagnostics.
38.09 Define the Exception base contract.
38.10 Define user-defined exception classes.
38.15 Define Finally blocks.
39.01 Define the Disposable interface contract.
39.02 Define Using declarations.
39.08 Define Defer statements and blocks.
39.09 Define Defer registration timing.
39.10 Define reverse-order deferred execution.
39.11 Define deferred variable capture semantics.
39.12 Define interaction between Defer and manual release.
39.13 Prevent duplicate cleanup through explicit and deferred release.
39.14 Define interaction between destructors and deferred actions.
39.15 Define restrictions on control flow inside cleanup blocks.
39.16 Define resource-release failure behaviour.
40.01 Define Async function syntax.
40.02 Define Await expressions.
40.03 Define Task result contracts.
40.04 Define asynchronous return semantics.
40.05 Define Async function lowering into state machines.
40.06 Define ownership across suspension points.
40.07 Define restrictions on borrowed references surviving suspension.
40.08 Define asynchronous cancellation semantics.
40.09 Define task destruction and cleanup.
40.10 Define structured parent-child task lifetimes.
40.11 Define transferable and thread-safe type contracts.
40.12 Define shared mutable-state restrictions.
40.16 Define data-race semantics.
40.17 Define concurrent resource ownership.
40.18 Define Lock syntax where supplied by packages.
40.19 Define guaranteed lock release.
40.20 Define bounded channel and backpressure semantics.
40.21 Define detached task restrictions.
40.22 Define diagnostics for unsafe concurrent access and unresolved task ownership.
41.01 Define the generic @Attribute grammar.
41.02 Define attribute arguments.
41.03 Define named attribute arguments.
41.04 Define constant attribute argument requirements.
41.05 Define valid attribute targets.
41.06 Define multiple attributes on one declaration.
41.07 Define duplicate and conflicting attributes.
41.08 Define user-developed attribute classes.
41.09 Define metadata-only attributes.
41.10 Define semantic validation attributes.
41.11 Define transformation attributes.
41.12 Define trusted intrinsic attributes.
41.13 Define Requires preconditions.
41.14 Define Ensures postconditions.
41.15 Define class Invariant contracts.
41.17 Define CompileTime functions.
41.21 Define compile-time memory and resource budgets.
42.06 Define type syntax extensions.
42.07 Define modifier and member extensions.
42.08 Define pattern syntax extensions.
42.09 Define operator and literal extensions.
42.10 Define grammar Pattern declarations.
42.11 Define typed grammar captures.
42.12 Define optional and repeated grammar elements.
42.13 Define Expand transformation contracts.
42.14 Define Quote syntax construction.
42.15 Define Splice syntax insertion.
42.16 Define hygienic generated identifiers.
42.17 Define explicit capture of external identifiers.
42.18 Define syntax-tree ownership.
43.03 Define native library attributes.
43.04 Define external symbol attributes.
43.05 Define calling convention attributes.
43.08 Define foreign ownership-transfer contracts.
43.10 Define Asm block grammar.
43.21 Define assembly control-flow restrictions.
43.23 Define assembly-only function support.
43.24 Define restrictions on naked or custom-prologue functions.
44.02 Define static class Main entry-point signatures.
44.04 Define argument collection entry-point signatures.
45.03 Define Test declarations through Robix.Language.Testing.
45.05 Define named test cases.
45.08 Define Input blocks.
45.09 Define Processing blocks.
45.10 Define Expect blocks.
45.12 Define expected error assertions.
45.13 Define expected exception assertions.
45.14 Define expected diagnostic assertions.
45.15 Define memory-leak test contracts.
45.17 Define maximum memory and allocation contracts.
45.18 Define setup and teardown semantics.
45.19 Define parameterized tests.
46.05 Define FormatVersion and Version properties.
46.07 Define source-file configuration.
46.22 Reserve advanced .rxp sections for Phase 49 without introducing separate configuration formats.
47.04 Define suppression of Void expression results.
47.10 Define incomplete package-provided syntax.
47.18 Define session-owned resource lifetimes.
47.19 Define resource cleanup during session reset and termination.
47.20 Define interactive diagnostics without invented physical source filenames.
48.17 Define concurrency verification.
48.22 Prevent invalid programs from reaching LLVM lowering.
49.19 Define memory-growth diagnostics.
49.20 Define unsafe operation diagnostics.
49.22 Define recoverable parser error boundaries.
49.24 Require diagnostic references to applicable specification rules.
49.25 Reserve exact final diagnostic numbers for registry reconciliation in Phase 5.
50.04 Resolve nullable notation versus error-propagation notation.
50.06 Resolve lambda arrows versus map literal separators.
50.20 Verify grammar consistency between bootstrap and self-hosted implementations.
51.04 Create an interface and inheritance example.
51.05 Create a struct and value-semantics example.
51.06 Create a generic collection example.
51.07 Create an operator overload example.
51.14 Create an unbounded collection-growth rejection example.
51.19 Create a package-defined syntax example.
51.20 Create a custom operator example.
51.21 Create an inline assembly example.
51.22 Create a foreign-function example.
51.24 Create a selective dependency-verification example.
51.26 Create an interactive REPL example.
51.27 Create a freestanding Bedrock example.
51.30 Assign each example to the specification rules it verifies.
52.01 Complete the authoritative lexical grammar.
52.02 Complete the initial kernel EBNF grammar.
52.03 Complete the contextual keyword registry.
52.04 Complete the package-defined syntax registry.
52.05 Complete the operator precedence and associativity table.
52.06 Complete declaration and expression specifications.
52.07 Complete the fundamental type-system specification.
52.08 Complete object-oriented and procedural semantic rules.
52.09 Complete ownership, borrowing and lifetime semantics.
52.10 Complete automatic and manual memory-management rules.
52.11 Complete mandatory memory-safety verification rules.
52.12 Complete memory-growth and retention semantics.
52.13 Complete unsafe, native layout and interoperability contracts.
52.14 Complete error, exception and resource-cleanup semantics.
52.15 Complete concurrency and asynchronous semantic contracts.
52.16 Complete syntax-extension grammar and transformation contracts.
52.17 Complete application entry-point and ExitCode semantics.
52.18 Complete test-source and selective-testing semantic rules.
52.19 Complete the bootstrap .rxp grammar.
52.20 Complete the interactive interpreter grammar.
52.21 Complete the semantic verification ordering specification.
52.22 Resolve or explicitly defer all identified grammar ambiguities.
52.23 Verify consistency with every confirmed Phase 1 requirement.
52.24 Confirm that no garbage-collected runtime is required.
52.25 Confirm that no separate lock or dependency file is introduced.
52.26 Confirm that .rxu and .rx3d implementation remains excluded.
52.27 Record approved architectural decisions and their reasons.
52.28 Approve the specification as the implementation reference for subsequent phases.

## Phase 3

01.01 Establish Robix as the root development repository.
01.02 Initialize the Git repository.
01.03 Separate development sources from generated build artifacts.
01.04 Separate bootstrap C++ sources from Robix implementation sources.
01.05 Separate compiler and interpreter entry-point implementations.
01.06 Establish a shared frontend architecture for both executables.
01.07 Separate compiler-specific native code generation from interpretation.
01.08 Establish a common location for shared implementation components.
01.09 Establish a dedicated location for native bindings.
01.10 Establish a dedicated location for automated development tests.
01.11 Establish a dedicated location for benchmark programs.
01.12 Establish a dedicated location for development scripts and tools.
01.13 Establish a dedicated location for release-generation infrastructure.
01.14 Establish a dedicated location for architectural specifications.
01.15 Prevent development-only directories from becoming mandatory end-user installation directories.
01.16 Document the purpose and ownership of every root directory.
01.17 Enforce PascalCase naming for Robix-managed directories.
01.18 Identify exceptions for conventional external-tool filenames and directories.
02.01 Create the Bootstrap directory.
02.02 Create Bootstrap/Source for C++ implementation sources.
02.03 Create Bootstrap/Include for C++ declarations and public headers.
02.04 Create Bootstrap/Tests for bootstrap-specific tests.
02.05 Create Bootstrap/Bindings for necessary native interoperability bindings.
02.06 Create Bootstrap/Platform for platform-specific implementations.
02.07 Create Bootstrap/Runtime for minimal native startup and runtime support.
02.08 Create Bootstrap/Tools for bootstrap-only development utilities.
02.09 Create Bootstrap/CMakeLists.txt.
02.10 Create the initial C++ bootstrap entry-point source file.
02.11 Create the initial bootstrap build target.
02.12 Separate internal implementation headers from public native bindings.
02.13 Keep all bootstrap-generated object files outside source directories.
02.14 Keep generated LLVM artifacts outside source directories.
02.15 Define how bootstrap sources are identified and compiled.
02.16 Define the supported bootstrap compiler configurations.
02.17 Prevent unnecessary application frameworks from entering the bootstrap.
02.18 Document the minimum responsibilities of the C++ bootstrap.
03.01 Reserve a source-management component.
03.02 Reserve a diagnostic component.
03.03 Reserve a lexical-analysis component.
03.04 Reserve a parsing component.
03.05 Reserve a syntax-tree component.
03.06 Reserve a symbol-resolution component.
03.07 Reserve a type-system component.
03.08 Reserve a semantic-verification component.
03.09 Reserve an ownership-analysis component.
03.10 Reserve a lifetime-analysis component.
03.11 Reserve a memory-growth-analysis component.
03.12 Reserve a control-flow component.
03.13 Reserve an intermediate-representation component.
03.14 Reserve an LLVM-lowering component.
03.15 Reserve a native-target component.
03.16 Reserve an object-emission component.
03.17 Reserve a linking component.
03.18 Reserve a minimal project-loading component.
03.19 Reserve a bootstrap module-loading component.
03.20 Reserve a conformance-testing component.
03.21 Allow closely related components to share directories until their size justifies separation.
03.22 Prevent speculative empty source files from being mistaken for implemented functionality.
04.01 Create a dedicated Source directory for the Robix-written toolchain.
04.02 Create/Compiler for compiler-specific implementation and orchestration.
04.03 Create Interpreter for interpreter-specific implementation and orchestration.
04.04 Create Shared for common internal toolchain components.
04.05 Create Runtime for Robix-written runtime components.
04.06 Create Tools for package, project and development-tool orchestration.
04.07 Create the initial Compiler.rxp project definition.
04.08 Create the initial Interpreter.rxp project definition.
04.09 Create the initial Runtime.rxp project definition where separately built runtime artifacts are required.
04.10 Establish one authoritative implementation for each shared compiler component.
04.11 Define how Robix-written components are consumed by both executables.
04.12 Support progressive replacement of C++ components with Robix implementations.
04.13 Prevent duplicated lexer, parser and semantic-analysis implementations in the mature tools.
04.14 Reserve Robix-native interface boundaries for LLVM bindings.
04.15 Reserve Robix-native interface boundaries for platform bindings.
04.16 Ensure all Robix implementation source files use .rx.
04.17 Ensure all Robix implementation test files use .test.rx.
04.18 Ensure every Robix project and package manifest uses .rxp.
04.19 Prohibit separate proprietary implementation metadata formats.
04.20 Document which components initially belong to C++ and which belong to Robix.
05.01 Establish the Robixc application entry-point location.
05.02 Establish native compilation orchestration.
05.03 Establish compilation-context management.
05.04 Establish target-selection orchestration.
05.05 Establish verified intermediate-representation generation.
05.06 Establish LLVM lowering.
05.07 Establish LLVM optimization orchestration.
05.08 Establish target object emission.
05.09 Establish native linking orchestration.
05.10 Establish executable-generation orchestration.
05.11 Establish static-library-generation orchestration.
05.12 Establish shared-library-generation orchestration.
05.13 Establish native debugging-information generation.
05.14 Establish compiler-specific warning handling.
05.15 Reserve the compiler-only raw integer exit-code warning implementation location.
05.16 Keep reusable compiler algorithms in Robix.Compiler rather than duplicating them in the Robixc executable.
05.17 Keep the Robixc executable primarily responsible for coordinating reusable compiler infrastructure.
06.01 Establish the Robix application entry-point location.
06.02 Establish file-execution orchestration.
06.03 Establish interactive REPL orchestration.
06.04 Establish interpreted execution-state management.
06.05 Establish verified intermediate-representation execution.
06.06 Establish session-variable and declaration management.
06.07 Establish runtime allocation tracking.
06.08 Establish runtime resource tracking.
06.09 Establish interactive memory-inspection support.
06.10 Establish source-level interpretation debugging.
06.11 Establish selective test-execution orchestration.
06.12 Establish standalone assembly-execution orchestration.
06.13 Establish command-line package-management orchestration.
06.14 Establish project-creation orchestration.
06.15 Establish custom project-task execution.
06.16 Reuse the shared compiler verification infrastructure.
06.17 Prevent interpreter-specific implementations from weakening mandatory language rules.
06.18 Exclude compiler-only warning policies from ordinary interpreter verification.
07.01 Identify components required by both Robix and Robixc.
07.02 Establish shared command-line argument handling.
07.03 Establish shared source-file handling.
07.04 Establish shared diagnostic representation.
07.05 Establish shared diagnostic rendering.
07.06 Establish shared terminal color infrastructure.
07.07 Establish shared package and import resolution.
07.08 Establish shared project configuration loading.
07.09 Establish shared frontend orchestration.
07.10 Establish shared semantic verification.
07.11 Establish shared ownership verification.
07.12 Establish shared memory-growth verification.
07.13 Establish shared test-selection infrastructure.
07.14 Establish shared dependency verification.
07.15 Establish shared execution-summary formatting.
07.16 Establish shared exit-code handling.
07.17 Establish shared version and build information.
07.18 Establish shared target identification.
07.19 Prevent cyclic dependencies between shared components and executable entry points.
07.20 Assign reusable public functionality to the appropriate professional built-in package.
08.01 Establish a dedicated native-binding source location.
08.02 Define the native interface between Robix and LLVM.
08.03 Prefer stable C-compatible interfaces where practical.
08.04 Define the location of C++ bridge implementations for facilities unavailable through existing native interfaces.
08.05 Define platform-specific Windows bindings.
08.06 Define platform-specific Linux bindings.
08.07 Reserve architecture-specific native interfaces.
08.08 Define native memory-allocation entry points.
08.09 Define native executable-startup entry points.
08.10 Define operating-system termination entry points.
08.11 Define native file and terminal integration boundaries.
08.12 Define native thread and synchronization integration boundaries.
08.13 Define native assembly integration boundaries.
08.14 Define native debugger integration boundaries.
08.15 Require explicit ownership contracts for native handles.
08.16 Separate binding declarations from higher-level Robix package implementations.
08.17 Keep platform-specific dependencies outside the portable language kernel.
08.18 Prevent C++ standard-library objects from becoming part of Robix's public ABI.
08.19 Document required native symbols and calling conventions.
08.20 Ensure native binding artifacts are distinguishable by target architecture.
09.01 Define the directory or build-stage identity of Stage0.
09.02 Define the directory or build-stage identity of Stage1.
09.03 Define the directory or build-stage identity of Stage2.
09.04 Define the directory or build-stage identity of Stage3.
09.05 Keep bootstrap-generation executables separate from distributed executables.
09.06 Prevent one compiler generation from overwriting the previous generation.
09.07 Record which compiler generated each bootstrap-stage artifact.
09.08 Record the source revision used for each bootstrap generation.
09.09 Record target and optimization settings for bootstrap artifacts.
09.10 Support rebuilding Robix-written components with Stage0.
09.11 Support rebuilding the complete compiler with Stage1.
09.12 Support comparison of Stage2 and Stage3 outputs.
09.13 Reserve generated locations for bootstrap equivalence reports.
09.14 Support rollback to a previously verified compiler generation.
09.15 Preserve the original C++ bootstrap as a recovery implementation.
09.16 Allow C++ components to be retired progressively without moving unrelated Robix source files.
09.17 Define a clear boundary between bootstrap-specific code and permanent native bindings.
09.18 Document the complete bootstrap dependency chain.
10.01 Create Packages.
10.02 Create Packages/Builtin.
10.03 Create Packages/Installed.
10.04 Require Packages/Installed to be empty in a fresh distribution.
10.05 Use one directory for each independently distributed built-in package.
10.06 Use qualified PascalCase package names as directory names.
10.07 Keep each built-in package directory flat according to the established design.
10.08 Allow a package to contain numerous related .rx source modules.
10.09 Allow a package to contain numerous related .test.rx files.
10.10 Require package manifests to use .rxp.
10.11 Allow namespaces to organize public APIs without separate package installation.
10.12 Prevent unnecessary independently distributed micro-packages.
10.13 Allow source files and compiled native artifacts to coexist in built-in package directories.
10.14 Support multiple target architectures within each built-in package directory.
10.15 Use target-qualified artifact names to prevent collisions.
10.16 Define which package source and test files are distributed.
10.17 Ensure built-in package paths can be resolved without external registry access.
10.18 Prevent built-in packages from depending implicitly on user-installed packages.
10.19 Prevent the package manager from silently replacing built-in packages.
10.20 Define how official built-in package versions are associated with toolchain releases.
11.01 Create Packages/Builtin/Robix.Core.
11.02 Create Packages/Builtin/Robix.Language.
11.03 Create Packages/Builtin/Robix.Memory.
11.04 Create Packages/Builtin/Robix.Collections.
11.05 Create Packages/Builtin/Robix.Text.
11.06 Create Packages/Builtin/Robix.Numerics.
11.07 Create Packages/Builtin/Robix.Console.
11.08 Create Packages/Builtin/Robix.Files.
11.09 Create Packages/Builtin/Robix.Time.
11.10 Create Packages/Builtin/Robix.Diagnostics.
11.11 Create Packages/Builtin/Robix.Testing.
11.12 Define the package manifest naming convention.
11.13 Create minimal valid manifests when the bootstrap project loader can consume them.
11.14 Define package ownership and intended API boundaries.
11.15 Mark unimplemented package capabilities accurately.
11.16 Do not expose placeholder implementations as production-ready APIs.
12.01 Create Packages/Builtin/Robix.Compiler.
12.02 Create Packages/Builtin/Robix.Projects.
12.03 Create Packages/Builtin/Robix.Development.
12.04 Assign reusable frontend components to Robix.Compiler.
12.05 Assign lexical and parsing extension APIs to Robix.Compiler.
12.06 Assign semantic and memory-analysis extension APIs to Robix.Compiler.
12.07 Assign typed intermediate-representation APIs to Robix.Compiler.
12.08 Assign project and package-management APIs to Robix.Projects.
12.09 Assign build-graph and incremental-build APIs to Robix.Projects.
12.10 Assign debugging and language-server infrastructure to Robix.Development.
12.11 Assign formatter, refactoring and completion infrastructure to Robix.Development.
12.12 Keep executable orchestration separate from reusable public APIs.
12.13 Prevent circular dependencies between compiler and development packages.
13.01 Reserve Packages/Builtin/Robix.Systems.
13.02 Reserve Packages/Builtin/Robix.Hardware.
13.03 Reserve Packages/Builtin/Robix.Assembly.
13.04 Reserve Packages/Builtin/Robix.Interop.
13.05 Define native package dependency boundaries.
13.06 Define architecture-specific namespaces within Robix.Assembly.
13.07 Define platform-specific namespaces within Robix.Systems.
13.08 Define hardware abstraction namespaces within Robix.Hardware.
13.09 Define ABI and foreign-function namespaces within Robix.Interop.
13.10 Define which packages support hosted execution.
13.11 Define which packages support freestanding execution.
13.12 Define which packages require platform-native libraries.
13.13 Prevent hardware-specific APIs from becoming mandatory Robix.Core dependencies.
14.01 Reserve Robix.Concurrency.
14.02 Reserve Robix.Network.
14.03 Reserve Robix.Serialization.
14.04 Reserve Robix.Security.
14.05 Reserve Robix.Database.
14.06 Reserve Robix.Application.
14.07 Reserve Robix.Web.
14.08 Reserve Robix.Mathematics.
14.09 Reserve Robix.Physics.
14.10 Reserve Robix.Science.
14.11 Reserve Robix.Media.
14.12 Reserve Robix.Simulation.
14.13 Reserve Robix.Robotics.
14.14 Reserve Robix.ArtificialIntelligence.
14.15 Reserve Robix.Graphics for programmatic graphics functionality.
14.16 Reserve Robix.Gaming for supported non-declarative game-development functionality.
14.17 Defer the implementation of Robix.UserInterface.
14.18 Defer package functionality requiring the .rxu frontend.
14.19 Defer package functionality requiring the .rx3d frontend.
14.20 Create physical package directories when implementation begins rather than requiring empty placeholders for every future package.
14.21 Document package dependency layering and ownership.
14.22 The custom package can name anything but can't start from Robix. for example Robix.Smething.
15.01 Require a PackageName.rxp manifest.
15.02 Allow a primary PackageName.rx source module.
15.03 Allow additional descriptive .rx source modules.
15.04 Allow corresponding descriptive .test.rx test files.
15.05 Require PascalCase source filenames.
15.06 Use .test.rx as the canonical test filename suffix.
15.07 Prevent test files from being discovered as production source.
15.08 Define source-module identities independently from physical filenames where necessary.
15.09 Define how one package exposes declarations from multiple files.
15.10 Define namespace-to-module relationships.
15.11 Define public API and internal implementation visibility.
15.12 Allow package documentation in conventional documentation formats.
15.13 Allow conventional license and attribution files.
15.14 Allow required native binary dependencies.
15.15 Allow target-specific object files and libraries.
15.16 Require package manifests to identify source, test and native artifact roles.
15.17 Keep all authoritative package metadata in .rxp.
15.18 Prohibit separate lock files inside package directories.
15.19 Prohibit hidden package configuration formats that duplicate .rxp.
16.01 Define Packages/Installed/PackageName/Version as the canonical installed-package path.
16.02 Support multiple versions of the same package simultaneously.
16.03 Prevent different versions from overwriting one another.
16.04 Require installed packages to contain a valid .rxp manifest.
16.05 Store package integrity information in the corresponding .rxp records.
16.06 Define exact package-version directory naming.
16.07 Validate package names before using them as filesystem paths.
16.08 Prevent package names from escaping the installation root.
16.09 Define staging locations for incomplete package installations.
16.10 Ensure incomplete installations are never treated as installed packages.
16.11 Support atomic installation completion.
16.12 Define behavior when an identical package version is already installed.
16.13 Define behavior when package content conflicts with an existing version.
16.14 Prevent removal from one project from deleting versions needed elsewhere.
16.15 Provide an explicit cleanup policy for unused installed versions.
16.16 Define package installation permissions.
16.17 Avoid requiring administrator privileges for routine user-package management where possible.
16.18 Define configurable installation roots where supported.
16.19 Ensure project dependency information remains inside the project .rxp.
16.20 Prohibit generation of Robix.lock or equivalent dependency files.
17.01 Use .exe for Windows executable outputs.
17.02 Use conventional executable names without mandatory extensions on Linux.
17.03 Use .obj or the approved native object extension for Windows targets.
17.04 Use .o for Linux target object files.
17.05 Use .lib for Windows static libraries and import libraries.
17.06 Use .a for Linux static libraries.
17.07 Use .dll for Windows shared libraries.
17.08 Use .so for Linux shared libraries.
17.09 Reserve .ll for optional emitted LLVM textual IR.
17.10 Reserve .bc for optional emitted LLVM bitcode.
17.11 Support conventional .asm and .s assembly files.
17.12 Support .elf and .bin for applicable Bedrock outputs.
17.13 Support .img and other conventional bootable image formats where required.
17.14 Support native debug information formats.
17.15 Support conventional linker-map outputs.
17.16 Use target-qualified names for native package artifacts.
17.17 Distinguish WindowsX64 and WindowsARM64 artifacts.
17.18 Distinguish LinuxX64 and LinuxARM64 artifacts.
17.19 Distinguish static libraries from import libraries when both use .lib.
17.20 Define artifact naming for individual source modules.
17.21 Define artifact naming for package-level compiled libraries.
17.22 Prevent filename collisions between different source modules.
17.23 Prevent filename collisions between different target architectures.
17.24 Prevent incompatible build configurations from overwriting cached artifacts.
17.25 Preserve native-loader-compatible library filenames when staging application dependencies.
18.01 Create a dedicated generated Build directory.
18.02 Keep build artifacts outside authoritative source directories.
18.03 Use Build/ProjectName/Target as the standard final-output hierarchy.
18.04 Use Build/FileName/Target for standalone native compilation.
18.05 Support WindowsX64 output directories.
18.06 Support WindowsARM64 output directories.
18.07 Support LinuxX64 output directories.
18.08 Support LinuxARM64 output directories.
18.09 Reserve target directories for future Bedrock compilation.
18.10 Separate final executables from intermediate objects.
18.11 Separate static libraries from shared libraries where necessary.
18.12 Separate debugging symbols from temporary compiler outputs.
18.13 Reserve generated report locations.
18.14 Reserve generated test-output locations.
18.15 Reserve generated assembly and LLVM IR locations.
18.16 Reserve temporary compilation locations.
18.17 Define internal build-profile separation.
18.18 Prevent Debug and Release artifacts from being incorrectly reused.
18.19 Keep bootstrap builds separate from user-project builds.
18.20 Allow Build to be removed and regenerated.
18.21 Prevent Clean operations from deleting authoritative source or configuration.
19.01 Establish generated cache locations.
19.02 Reserve lexical-analysis cache storage.
19.03 Reserve syntax-tree cache storage.
19.04 Reserve symbol-resolution cache storage.
19.05 Reserve semantic-verification cache storage.
19.06 Reserve ownership-verification cache storage.
19.07 Reserve lifetime-analysis cache storage.
19.08 Reserve memory-growth-analysis cache storage.
19.09 Reserve syntax-expansion cache storage.
19.10 Reserve test-result cache storage.
19.11 Reserve compiled-object cache storage.
19.12 Reserve native-linking cache storage.
19.13 Define content-based cache identity principles.
19.14 Include compiler-version identity in applicable cache keys.
19.15 Include dependency-content identity in applicable cache keys.
19.16 Include syntax-extension versions in applicable cache keys.
19.17 Include target architecture and ABI in applicable cache keys.
19.18 Include optimization and safety settings in applicable cache keys.
19.19 Define cache invalidation after relevant source changes.
19.20 Define cache invalidation after relevant dependency changes.
19.21 Prevent outdated verification results from bypassing mandatory safety checks.
19.22 Prevent cached test results from altering explicit test-selection scope.
19.23 Ensure cache corruption cannot silently authorize invalid compilation.
19.24 Allow complete cache removal without losing project configuration.
19.25 Do not treat generated cache records as separate dependency lock files.
20.01 Define the installed Robix root directory.
20.02 Create the Bin directory.
20.03 Create the Packages directory.
20.04 Create Packages/Builtin.
20.05 Create Packages/Installed.
20.06 Create the Shared directory.
20.07 Create the Documentation directory.
20.08 Create the Library directory.
20.09 Preserve the agreed installation hierarchy.
20.10 Keep compiler implementation source directories out of the normal installed distribution.
20.11 Keep C++ bootstrap source directories out of the normal installed distribution.
20.12 Keep development-only build scripts out of the normal installed distribution.
20.13 Ensure installed tools can locate their associated packages.
20.14 Ensure installed tools can locate native runtime support files.
20.15 Support relocating the installation where practical.
20.16 Resolve installation-relative paths reliably.
20.17 Prevent reliance on the current working directory for locating built-in packages.
20.18 Document required and optional installation components.
21.01 Reserve Bin/Robix for the Linux interpreter executable.
21.02 Reserve Bin/Robixc for the Linux compiler executable.
21.03 Reserve Bin/Robix.exe for the Windows interpreter executable.
21.04 Reserve Bin/Robixc.exe for the Windows compiler executable.
21.05 Require Robix to be a native executable.
21.06 Require Robixc to be a native executable.
21.07 Prohibit shell scripts as replacements for the primary executables.
21.08 Reserve an optional native Assembler executable when necessary.
21.09 Define how executables determine their installation root.
21.10 Support installation of the Bin directory into the user's PATH.
21.11 Define executable permissions for Linux installations.
21.12 Define Windows executable deployment requirements.
21.13 Prevent development bootstrap executables from replacing production Robix binaries.
21.14 Ensure executable names retain the established capitalization.
21.15 Reserve version-reporting and platform-identification metadata.
21.16 Ensure executable startup can detect incomplete or incompatible installations.
22.01 Reserve Shared for platform-specific and cross-compilation support files.
22.02 Define Windows target-support organization.
22.03 Define Linux target-support organization.
22.04 Separate X64 and ARM64 target-support files.
22.05 Reserve target-specific native startup objects.
22.06 Reserve target-specific runtime libraries.
22.07 Reserve target-specific linker support.
22.08 Reserve supported native system-library interfaces.
22.09 Reserve LLVM runtime dependencies where distribution requires them.
22.10 Reserve native binding libraries where appropriate.
22.11 Define target sysroot references and compatibility requirements.
22.12 Identify SDK and toolchain components that must be supplied externally.
22.13 Prevent unauthorized redistribution of restricted third-party SDK files.
22.14 Record native dependency licenses and attribution.
22.15 Prevent incompatible architecture files from being loaded at runtime.
22.16 Validate target-support availability before compilation.
22.17 Distinguish host-required files from cross-compilation-only files.
22.18 Allow unused target-support components to be omitted from smaller installations.
23.01 Reserve Library exclusively for compiled components belonging to Robix itself.
23.02 Store compiled shared toolchain components in Library where required.
23.03 Store compiled compiler-infrastructure artifacts in Library where required.
23.04 Store compiled interpreter-infrastructure artifacts in Library where required.
23.05 Store compiled internal runtime support artifacts in Library where appropriate.
23.06 Distinguish target-specific internal libraries.
23.07 Distinguish host-only toolchain libraries from target runtime libraries.
23.08 Use conventional native object and library formats.
23.09 Prevent ordinary user-project object files from entering Library.
23.10 Prevent ordinary user-project executables from entering Library.
23.11 Prevent user-installed packages from being stored in Library.
23.12 Prevent Library from becoming a second general-purpose package directory.
23.13 Ensure internal-library dependencies can be located reliably.
23.14 Document the relationship between Library, Shared and Packages/Builtin.
24.01 Keep the initially installed Documentation directory empty as requested.
24.02 Maintain development specifications separately from the initially distributed Documentation directory.
24.03 Reserve development documentation for the Phase 1 constitution.
24.04 Reserve development documentation for the Phase 2 grammar.
24.05 Reserve architectural decision records.
24.06 Reserve bootstrap architecture documentation.
24.07 Reserve ownership and memory-model documentation.
24.08 Reserve project-system documentation.
24.09 Reserve package-system documentation.
24.10 Reserve diagnostic-system documentation.
24.11 Reserve native ABI documentation.
24.12 Reserve future language-book content.
24.13 Reserve future standard-package API references.
24.14 Reserve future compiler and interpreter command references.
24.15 Reserve future assembly and Bedrock development guides.
24.16 Separate contributor documentation from end-user documentation.
24.17 Use conventional documentation formats without introducing new Robix language formats.
24.18 Define how completed documentation is staged into the installed Documentation directory.
25.01 Create a central Tests directory for toolchain-wide verification.
25.02 Reserve bootstrap conformance tests.
25.03 Reserve lexer conformance tests.
25.04 Reserve parser conformance tests.
25.05 Reserve semantic verification tests.
25.06 Reserve type-system tests.
25.07 Reserve ownership and lifetime tests.
25.08 Reserve memory-leak rejection tests.
25.09 Reserve memory-growth rejection tests.
25.10 Reserve syntax-extension tests.
25.11 Reserve interpreter execution tests.
25.12 Reserve native compiler execution tests.
25.13 Reserve interpreter-versus-compiler differential tests.
25.14 Reserve bootstrap-stage comparison tests.
25.15 Reserve package-management tests.
25.16 Reserve project-system tests.
25.17 Reserve command-line interface tests.
25.18 Reserve diagnostic-rendering tests.
25.19 Reserve native interoperability tests.
25.20 Reserve assembly tests.
25.21 Reserve target-specific tests.
25.22 Reserve security and malformed-input tests.
25.23 Keep package-specific .test.rx tests within their appropriate package directories.
25.24 Prevent negative test fixtures from entering production source discovery.
25.25 Define how expected-invalid programs are represented in conformance tests.
25.26 Define temporary and generated test-output locations.
25.27 Support selective testing without requiring execution of unrelated test suites.
25.28 Ensure test dependencies are verified independently of test-suite selection.
26.01 Create a Benchmarks directory.
26.02 Reserve equivalent C benchmark implementations.
26.03 Reserve equivalent Robix benchmark implementations.
26.04 Reserve arithmetic benchmarks.
26.05 Reserve function-call benchmarks.
26.06 Reserve collection benchmarks.
26.07 Reserve memory-allocation benchmarks.
26.08 Reserve ownership and destruction benchmarks.
26.09 Reserve native interoperability benchmarks.
26.10 Reserve scientific computation benchmarks.
26.11 Reserve concurrency benchmarks.
26.12 Reserve startup-time benchmarks.
26.13 Reserve executable-size benchmarks.
26.14 Reserve compiler-performance benchmarks.
26.15 Reserve long-running memory-stability benchmarks.
26.16 Separate safe and explicitly low-level benchmark variants.
26.17 Record benchmark target and toolchain information.
26.18 Keep generated benchmark executables and measurements outside source directories.
26.19 Prevent benchmarks from being mistaken for language conformance tests.
27.01 Define the default generated project root.
27.02 Require the main project definition to use ProjectName.rxp.
27.03 Create a standard Source directory for general project sources.
27.04 Create a standard Tests directory when testing infrastructure is required.
27.05 Create a standard Assets directory when appropriate.
27.06 Create a standard Tools directory for project-specific automation where required.
27.07 Create Build only when generated artifacts are needed.
27.08 Support project templates with different directory requirements.
27.09 Support user-defined source and test directories through .rxp.
27.10 Support standalone .rx files without requiring a project directory.
27.11 Support standalone .test.rx files without requiring .rxp.
27.12 Support testing explicitly selected directories without .rxp.
27.13 Prevent mandatory generation of unrelated project directories.
27.14 Prohibit creation of Robix.lock.
27.15 Prohibit creation of separate dependency manifests.
27.16 Ensure project dependencies remain referenced from .rxp rather than unnecessarily copied into each project.
28.01 Define the Application project category.
28.02 Define the initial Console application layout.
28.03 Reserve the Network application layout.
28.04 Reserve the Window application layout without implementing .rxu.
28.05 Define the standard Main.rx source location.
28.06 Define default entry-point configuration.
28.07 Define default source-discovery patterns.
28.08 Define default test-discovery patterns.
28.09 Define initial dependency configuration.
28.10 Define optional application asset locations.
28.11 Define the target-specific output layout.
28.12 Support Robix New ProjectName.
28.13 Support Robix New .
28.14 Support interactive project creation through Robix New.
28.15 Prevent accidental overwriting of existing nonempty project directories.
29.01 Define Canvas as the minimal project category.
29.02 Create the smallest useful Canvas project layout.
29.03 Allow Canvas projects without a predefined application architecture.
29.04 Avoid unnecessary source directories for very small projects.
29.05 Do not force classes, services or frameworks into Canvas projects.
29.06 Do not force hosted console dependencies into every Canvas project.
29.07 Allow developers to configure package dependencies as needed.
29.08 Allow Canvas projects to evolve into larger projects.
29.09 Define standalone file discovery in Canvas projects.
29.10 Keep Canvas project generation consistent with the five-format policy.
30.01 Define Bedrock as the low-level project category.
30.02 Define the Kernel project layout.
30.03 Define the OS project layout.
30.04 Define the BIOS project layout.
30.05 Define the Driver project layout.
30.06 Define the Bootloader project layout.
30.07 Define the Firmware project layout.
30.08 Reserve source locations for custom startup routines.
30.09 Reserve conventional assembly-file locations.
30.10 Reserve conventional linker-script locations.
30.11 Reserve hardware-specific source locations.
30.12 Reserve target-specific runtime components.
30.13 Support custom entry points.
30.14 Support custom allocator implementations.
30.15 Support target-specific executable and raw binary output.
30.16 Prevent mandatory hosted console runtime dependencies.
30.17 Prevent mandatory operating-system services.
30.18 Prevent mandatory heap allocation.
30.19 Keep all authoritative Bedrock project configuration inside .rxp.
30.20 Document which Bedrock templates are reserved rather than initially operational.
31.01 Use portable internal path abstractions.
31.02 Support Windows path separators.
31.03 Support Linux path separators.
31.04 Normalize paths without changing their intended filesystem identity.
31.05 Support absolute and relative paths.
31.06 Resolve relative project paths against the appropriate project root.
31.07 Resolve installation-relative package paths against the installation root.
31.08 Support spaces in directory and source-file names where naming rules permit.
31.09 Handle case-sensitive Linux filesystems.
31.10 Handle common case-insensitive Windows filesystems.
31.11 Enforce Robix identifier casing independently of host filesystem behavior.
31.12 Detect filename collisions that differ only in case.
31.13 Handle Unicode filesystem paths.
31.14 Define symbolic-link handling.
31.15 Detect recursive symbolic-link discovery loops.
31.16 Prevent unsafe traversal outside intended package and build roots.
31.17 Define filesystem permission error reporting.
31.18 Define missing-file and missing-directory error reporting.
31.19 Handle inaccessible native libraries gracefully.
31.20 Avoid hardcoded development-machine paths.
31.21 Ensure generated directory structures can be created on supported platforms.
32.01 Define one authoritative source of the toolchain version.
32.02 Define Robix and Robixc version consistency.
32.03 Define language specification versioning.
32.04 Define .rxp schema versioning.
32.05 Define package-version compatibility metadata.
32.06 Define native ABI-version compatibility metadata.
32.07 Define bootstrap implementation compatibility.
32.08 Define compiler-generation identity.
32.09 Define host platform and architecture metadata.
32.10 Define supported compilation-target metadata.
32.11 Record LLVM compatibility requirements.
32.12 Record build provenance where appropriate.
32.13 Keep version metadata inside appropriate .rxp records or generated binary information.
32.14 Prevent conflicting manually maintained version values.
32.15 Ensure Robix Version reports the actual executable version.
32.16 Ensure Robixc Version reports the actual compiler version.
32.17 Support distinguishing development, prerelease and production builds.
33.01 Define the repository's source-control boundaries.
33.02 Track authoritative C++ bootstrap source files.
33.03 Track authoritative Robix source files.
33.04 Track authoritative .test.rx files.
33.05 Track authoritative .rxp project and package files.
33.06 Track formal grammar and architectural documentation.
33.07 Track required native binding source files.
33.08 Track conventional build scripts required to reproduce the bootstrap.
33.09 Ignore generated Build artifacts.
33.10 Ignore generated cache directories.
33.11 Ignore temporary compiler and interpreter files.
33.12 Ignore generated benchmark executables.
33.13 Ignore ordinary generated native objects unless explicitly required as bootstrap seeds.
33.14 Ignore user-installed package contents.
33.15 Prevent accidental committing of credentials and secrets.
33.16 Document any intentionally tracked bootstrap binaries.
33.17 Record third-party source and binary provenance.
33.18 Define line-ending policies.
33.19 Define repository formatting conventions.
33.20 Require reproducible checkout and bootstrap procedures.
34.01 Establish a generated distribution-staging directory.
34.02 Generate the installed Bin hierarchy from verified executables.
34.03 Stage appropriate built-in package source files.
34.04 Stage appropriate built-in package test files.
34.05 Stage built-in .rxp manifests.
34.06 Stage required target-specific package libraries.
34.07 Stage required Shared support files.
34.08 Stage required internal Library artifacts.
34.09 Generate an empty Packages/Installed directory.
34.10 Generate the initially empty Documentation directory.
34.11 Exclude bootstrap development sources from normal release packages.
34.12 Exclude ordinary development caches from release packages.
34.13 Exclude temporary files from release packages.
34.14 Exclude unintended debugging artifacts.
34.15 Include required third-party licenses.
34.16 Verify executable and package version compatibility.
34.17 Verify that all required runtime dependencies are present.
34.18 Verify that no garbage-collected host runtime is required.
34.19 Support separate host distributions for supported architectures.
34.20 Allow selected cross-compilation support to be bundled.
34.21 Define reproducible distribution-generation procedures.
34.22 Prevent distribution staging from modifying authoritative package sources.
35.01 Define the installation-root selection policy.
35.02 Define per-user installation support.
35.03 Define system-wide installation support where appropriate.
35.04 Define PATH registration behavior.
35.05 Define installation permission requirements.
35.06 Define safe updates of Robix and Robixc.
35.07 Prevent partial executable replacement during an update.
35.08 Preserve user-installed packages during ordinary toolchain updates.
35.09 Detect incompatible built-in package versions.
35.10 Define preservation of user project files.
35.11 Define uninstall behavior for toolchain binaries.
35.12 Define optional removal of user-installed packages.
35.13 Prevent uninstallation from deleting unrelated directories.
35.14 Provide explicit error messages for incomplete installations.
35.15 Provide a repair or verification mechanism for missing installation components.
36.01 Verify that the C++ bootstrap directory can be built independently.
36.02 Verify that Robix-written implementation sources have a stable location.
36.03 Verify that compiler and interpreter source organization permits shared verification.
36.04 Verify that foundational package directories follow the agreed naming rules.
36.05 Verify that built-in package directories remain flat.
36.06 Verify that installed package paths support independent versions.
36.07 Verify target-specific native artifact naming.
36.08 Verify that Debug and Release intermediate artifacts cannot collide.
36.09 Verify that native executable and library outputs use appropriate target formats.
36.10 Verify that generated build data can be removed safely.
36.11 Verify that Build cleanup cannot remove authoritative source files.
36.12 Verify that the installed distribution contains the required five root directories.
36.13 Verify that Packages/Installed is initially empty.
36.14 Verify that installed Documentation is initially empty.
36.15 Verify that ordinary user-project artifacts cannot enter Library.
36.16 Verify that target-support files belong to the intended Shared locations.
36.17 Verify that all project and package configuration uses .rxp.
36.18 Verify that no separate dependency or lock file is generated.
36.19 Verify that .test.rx files are excluded from production source discovery.
36.20 Verify that .rxu and .rx3d implementation directories are not unnecessarily introduced.
36.21 Verify compatibility of the repository architecture with progressive self-hosting.
36.22 Verify that source ownership and package responsibilities are documented.
37.01 Approve the development repository hierarchy.
37.02 Approve the C++ bootstrap directory structure.
37.03 Approve the Robix implementation directory structure.
37.04 Approve the compiler and interpreter source boundaries.
37.05 Approve shared frontend and verification ownership.
37.06 Approve the native binding organization.
37.07 Approve the bootstrap-generation output structure.
37.08 Approve the built-in package directory standard.
37.09 Approve the installed-package versioned directory standard.
37.10 Approve native artifact naming conventions.
37.11 Approve intermediate and final build-output locations.
37.12 Approve cache organization and invalidation boundaries.
37.13 Approve the end-user installation hierarchy.
37.14 Approve user-project template layouts.
37.15 Approve documentation and development-specification organization.
37.16 Approve cross-platform filesystem rules.
37.17 Approve repository and version-control rules.
37.18 Approve distribution-staging and installation boundaries.
37.19 Confirm compatibility with the Phase 1 constitution.
37.20 Confirm compatibility with the Phase 2 specification.
37.21 Confirm that no additional proprietary Robix formats are introduced.
37.22 Confirm that no separate lock file is required.
37.23 Confirm that the architecture supports C++ to Robix self-hosting.
37.24 Confirm that all unresolved directory decisions are documented.
37.25 Prepare the repository for Phase 4 implementation.

## Phase 4

01.01 Establish LLVM as the official native code-generation backend.
01.02 Establish C++ as the initial bootstrap implementation language.
01.03 Select the C++ language standard required by the chosen LLVM release.
01.04 Select supported C++ bootstrap compilers.
01.05 Support an appropriate Windows native C++ toolchain.
01.06 Support an appropriate Linux native C++ toolchain.
01.07 Establish CMake as the temporary bootstrap build infrastructure.
01.08 Select compatible native linkers.
01.09 Select compatible static library archivers.
01.10 Select native object-file inspection tools.
01.11 Select native executable inspection tools.
01.12 Select native disassembly tools.
01.13 Select native debugging facilities.
01.14 Define minimum supported toolchain versions.
01.15 Define tested toolchain-version combinations.
01.16 Record the selected LLVM release and compatibility requirements.
01.17 Prevent ordinary Robix developers from requiring a C++ compiler for normal Robix compilation.
01.18 Keep the complete toolchain free from mandatory garbage-collected runtime dependencies.
01.19 Document which external tools must be bundled and which may be supplied by the developer.
02.01 Define Host as the platform executing Robix or Robixc.
02.02 Define Target as the platform for which native code is generated.
02.03 Define BuildPlatform separately where necessary for compiler bootstrapping.
02.04 Define operating-system identity.
02.05 Define processor-architecture identity.
02.06 Define processor instruction-set identity.
02.07 Define ABI identity.
02.08 Define native object-format identity.
02.09 Define runtime-environment identity.
02.10 Define build-profile identity.
02.11 Detect the actual host operating system.
02.12 Detect the actual host processor architecture.
02.13 Distinguish host architecture from process architecture.
02.14 Support explicit target selection.
02.15 Use a compatible host target when no target is specified.
02.16 Prevent accidental use of host ABI rules during cross-compilation.
02.17 Define unsupported host and target diagnostics.
02.18 Support future target registration without modifying fundamental language syntax.
03.01 Register WindowsX64.
03.02 Register WindowsARM64.
03.03 Register LinuxX64.
03.04 Register LinuxARM64.
03.05 Register BareMetalX64.
03.06 Register BareMetalARM64.
03.07 Distinguish hosted targets from freestanding targets.
03.08 Define canonical PascalCase target identifiers.
03.09 Define target aliases only where necessary.
03.10 Define target architecture and operating-system relationships.
03.11 Define target pointer width.
03.12 Define target endianness.
03.13 Define target ABI.
03.14 Define target object format.
03.15 Define target executable format.
03.16 Define target library formats.
03.17 Define target debug-information format.
03.18 Define target processor-feature capabilities.
03.19 Define target runtime requirements.
03.20 Define target linker requirements.
03.21 Define target installation-support requirements.
03.22 Define target availability states.
03.23 Prevent planned but unimplemented targets from being reported as operational.
03.24 Reserve extensibility for additional architectures and operating systems.
04.01 Define the mapping between Robix targets and LLVM target triples.
04.02 Map WindowsX64 to the selected Windows x86-64 LLVM environment.
04.03 Map WindowsARM64 to the selected Windows AArch64 LLVM environment.
04.04 Map LinuxX64 to the selected Linux x86-64 LLVM environment.
04.05 Map LinuxARM64 to the selected Linux AArch64 LLVM environment.
04.06 Map BareMetalX64 to an appropriate freestanding x86-64 target environment.
04.07 Map BareMetalARM64 to an appropriate freestanding AArch64 target environment.
04.08 Normalize LLVM target triples.
04.09 Validate target triples before code generation.
04.10 Initialize the required LLVM target backends.
04.11 Create target machines using the selected target triple.
04.12 Define target CPU selection.
04.13 Define processor-feature selection.
04.14 Define relocation-model selection.
04.15 Define code-model selection.
04.16 Define target optimization-level selection.
04.17 Obtain native data layouts from the configured target machine.
04.18 Apply the selected target triple to every LLVM module.
04.19 Apply the selected data layout to every LLVM module.
04.20 Prevent incompatible LLVM modules from being linked.
04.21 Define diagnostics for unavailable LLVM targets.
04.22 Define target-machine ownership and deterministic disposal.
05.01 Define the x86-64 architecture model.
05.02 Define the AArch64 architecture model.
05.03 Define processor register categories.
05.04 Define integer register capabilities.
05.05 Define floating-point register capabilities.
05.06 Define vector register capabilities.
05.07 Define instruction-pointer representation.
05.08 Define stack-pointer representation.
05.09 Define processor-status and flag representation.
05.10 Define register-width information.
05.11 Define target-supported instruction sets.
05.12 Define optional processor extensions.
05.13 Define architecture-specific addressing capabilities.
05.14 Define instruction-alignment requirements.
05.15 Define architecture-specific atomic-operation capabilities.
05.16 Define architecture-specific memory-ordering behaviour.
05.17 Define hardware capability detection.
05.18 Define architecture-specific restrictions for privileged instructions.
05.19 Prevent architecture-specific assumptions from entering portable Robix code.
06.01 Define a portable baseline CPU for each supported target.
06.02 Define generic processor-feature profiles.
06.03 Support explicitly selected target CPUs.
06.04 Support explicitly enabled processor features.
06.05 Support explicitly disabled processor features.
06.06 Distinguish portable builds from host-optimized builds.
06.07 Define the behaviour of native CPU optimization during cross-compilation.
06.08 Support x86-64 SIMD feature selection.
06.09 Support AArch64 SIMD feature selection.
06.10 Define floating-point hardware requirements.
06.11 Define optional hardware acceleration requirements.
06.12 Define compile-time processor-feature queries.
06.13 Define runtime processor-feature detection.
06.14 Support conditional compilation based on processor capabilities.
06.15 Define diagnostics for unsupported processor features.
06.16 Prevent unsupported instructions from silently entering portable builds.
06.17 Define runtime dispatch for optional optimized implementations.
06.18 Record required CPU features in applicable package and artifact metadata.
07.01 Define target pointer sizes.
07.02 Define target pointer alignment.
07.03 Define primitive integer sizes.
07.04 Define primitive integer alignments.
07.05 Define floating-point sizes and alignments.
07.06 Define Boolean storage representation.
07.07 Define character storage representation.
07.08 Define native-sized integer representation.
07.09 Define aggregate alignment rules.
07.10 Define array element stride.
07.11 Define struct field offsets.
07.12 Define internal struct padding.
07.13 Define trailing struct padding.
07.14 Define maximum supported alignment.
07.15 Define explicit custom alignment.
07.16 Define packed-layout behaviour.
07.17 Define unaligned-access restrictions.
07.18 Define zero-sized type representation if supported.
07.19 Define target endianness.
07.20 Define address-space-specific pointer layouts.
07.21 Expose target-dependent layout information to Robix.Compiler.
07.22 Expose appropriate layout information through Robix.Memory.
07.23 Require layout calculations to use target information rather than host sizeof results.
07.24 Verify Robix layout calculations against LLVM target data.
08.01 Define Int8 as a signed 8-bit integer.
08.02 Define UInt8 as an unsigned 8-bit integer.
08.03 Define Int16 and UInt16 representations.
08.04 Define Int32 and UInt32 representations.
08.05 Define Int64 and UInt64 representations.
08.06 Define Int128 and UInt128 support requirements.
08.07 Finalize Int and UInt as fixed-width language aliases.
08.08 Define ISize and USize using target pointer width.
08.09 Define Float16 support and target-dependent lowering.
08.10 Define Float32 representation.
08.11 Define Float64 representation.
08.12 Define supported extended floating-point representations.
08.13 Define Bool's semantic value representation.
08.14 Define Bool's memory representation.
08.15 Define Bool's foreign ABI conversion requirements.
08.16 Define Char's Unicode representation.
08.17 Define Byte representation or aliasing.
08.18 Define Void return representation.
08.19 Define Never as a non-returning semantic type.
08.20 Define native pointer representation.
08.21 Define borrowed reference representation.
08.22 Define nullable value representation requirements.
08.23 Define which primitive types are compiler intrinsics.
08.24 Expose primitive public APIs through Robix.Core without unnecessary runtime objects.
09.01 Define the Windows LLP64 C data model.
09.02 Define the Linux LP64 C data model for initial 64-bit targets.
09.03 Define the size differences between native C int and long.
09.04 Define target-dependent native C pointer sizes.
09.05 Define native C char signedness handling.
09.06 Define native C Boolean representation.
09.07 Define native C size_t and ptrdiff_t mappings.
09.08 Define native C wchar_t mappings.
09.09 Define target-specific long double interoperability.
09.10 Define native C enum representation rules.
09.11 Define C-compatible integer type aliases in Robix.Interop.
09.12 Prevent Robix Int from being incorrectly treated as every native C integer type.
09.13 Define explicit conversions between Robix and foreign ABI types.
09.14 Define portable representation checks.
09.15 Define compile-time foreign layout assertions.
09.16 Require exact target ABI representation for foreign declarations.
09.17 Test native type representations against equivalent C declarations.
10.01 Define a versioned Robix internal ABI.
10.02 Define function parameter representation.
10.03 Define function return-value representation.
10.04 Define primitive value passing.
10.05 Define struct value passing.
10.06 Define class reference passing.
10.07 Define ownership-transfer parameter representation.
10.08 Define borrowed-reference parameter representation.
10.09 Define mutable-reference parameter representation.
10.10 Define hidden parameters where required.
10.11 Define indirect aggregate returns.
10.12 Define function-pointer representation.
10.13 Define closure representation requirements.
10.14 Define virtual method dispatch representation.
10.15 Define interface dispatch representation.
10.16 Define generic specialization identity.
10.17 Define type metadata representation where required.
10.18 Define exception propagation ABI requirements.
10.19 Define destructor invocation ABI requirements.
10.20 Define runtime initialization ABI requirements.
10.21 Define package-to-package binary interoperability.
10.22 Define incompatible ABI detection.
10.23 Distinguish the Robix internal ABI from the external C ABI.
10.24 Allow future ABI evolution through explicit versioning.
11.01 Adopt the official Windows x64 ABI for external native calls.
11.02 Define integer and pointer argument passing.
11.03 Define floating-point argument passing.
11.04 Define stack-passed arguments.
11.05 Define register argument positions.
11.06 Define caller-saved registers.
11.07 Define callee-saved registers.
11.08 Define return registers.
11.09 Define required shadow-space allocation.
11.10 Define stack alignment at function boundaries.
11.11 Define aggregate parameter passing.
11.12 Define aggregate return-value handling.
11.13 Define variadic call requirements.
11.14 Define function-pointer compatibility.
11.15 Define function prologue and epilogue requirements.
11.16 Define native unwind-information requirements.
11.17 Define stack probing where required.
11.18 Define native callback requirements.
11.19 Verify interoperability with C functions compiled for Windows X64.
12.01 Adopt the System V AMD64 ABI for external Linux X64 calls.
12.02 Define integer and pointer argument registers.
12.03 Define floating-point and vector argument registers.
12.04 Define stack-passed argument rules.
12.05 Define caller-saved registers.
12.06 Define callee-saved registers.
12.07 Define return-value registers.
12.08 Define stack alignment.
12.09 Define aggregate argument classification.
12.10 Define aggregate return classification.
12.11 Define indirect aggregate returns.
12.12 Define variadic argument requirements.
12.13 Define red-zone usage in hosted programs.
12.14 Disable or appropriately restrict red-zone usage for kernel and interrupt-sensitive code.
12.15 Define function prologue and epilogue requirements.
12.16 Define unwind-information requirements.
12.17 Define native callback requirements.
12.18 Verify interoperability with C functions compiled for Linux X64.
13.01 Adopt the official Windows ARM64 ABI.
13.02 Define integer and pointer argument registers.
13.03 Define floating-point and SIMD argument registers.
13.04 Define stack-passed arguments.
13.05 Define return-value registers.
13.06 Define caller-saved and callee-saved registers.
13.07 Define platform-reserved register restrictions.
13.08 Define required stack alignment.
13.09 Define aggregate passing rules.
13.10 Define homogeneous floating-point aggregate behaviour.
13.11 Define variadic calling-convention differences.
13.12 Define indirect result locations.
13.13 Define stack probing requirements.
13.14 Define function unwind metadata.
13.15 Define native callback requirements.
13.16 Define optional instruction-extension compatibility.
13.17 Verify interoperability with C functions compiled for Windows ARM64.
14.01 Adopt AAPCS64 and the applicable Linux platform ABI.
14.02 Define integer and pointer argument registers.
14.03 Define floating-point and SIMD argument registers.
14.04 Define stack-passed argument rules.
14.05 Define return-value representation.
14.06 Define caller-saved and callee-saved registers.
14.07 Define platform-specific register restrictions.
14.08 Define stack alignment.
14.09 Define aggregate argument passing.
14.10 Define homogeneous aggregate classification.
14.11 Define indirect result passing.
14.12 Define variadic function requirements.
14.13 Define function prologue and epilogue behaviour.
14.14 Define unwind metadata requirements.
14.15 Define native callback requirements.
14.16 Verify interoperability with C functions compiled for Linux ARM64.
15.01 Define default struct field ordering.
15.02 Define sequential native-compatible struct layout.
15.03 Define packed struct layout.
15.04 Define explicit field-offset layout.
15.05 Define alignment attributes.
15.06 Define nested struct representation.
15.07 Define fixed-size array representation within structs.
15.08 Define union-compatible native layouts.
15.09 Define bit-field interoperability requirements.
15.10 Define default class object layout.
15.11 Define object identity representation.
15.12 Define base-class field placement.
15.13 Define derived-class field placement.
15.14 Define virtual method table requirements.
15.15 Define interface dispatch representation.
15.16 Define object-header requirements only where necessary.
15.17 Prevent unnecessary headers for value types.
15.18 Define layout requirements for move-only types.
15.19 Define layout requirements for manually managed objects.
15.20 Define optional runtime type metadata.
15.21 Define layout stability across compatible package releases.
15.22 Define compile-time SizeOf, AlignOf and OffsetOf contracts.
15.23 Verify native-compatible layouts against C reference structures.
16.01 Define native pointer-width requirements.
16.02 Define target address spaces.
16.03 Define pointer address representation.
16.04 Define null pointer representation.
16.05 Define pointer alignment requirements.
16.06 Define pointer arithmetic lowering.
16.07 Define pointer-to-integer conversion rules.
16.08 Define integer-to-pointer conversion rules.
16.09 Define pointer provenance requirements.
16.10 Define typed and untyped memory addressing.
16.11 Define one-past-end pointer restrictions.
16.12 Define pointer comparison restrictions.
16.13 Define address-space conversion restrictions.
16.14 Define memory-mapped hardware addressing.
16.15 Distinguish physical addresses from virtual addresses.
16.16 Define pinned memory representation.
16.17 Define direct memory access compatibility contracts.
16.18 Define aligned and explicitly unaligned memory operations.
16.19 Keep arbitrary raw pointer operations inside explicit unsafe boundaries.
16.20 Preserve pointer-related ownership and lifetime information before LLVM lowering.
17.01 Define function stack-frame requirements.
17.02 Define stack allocation representation.
17.03 Define local variable alignment.
17.04 Define stack growth direction for supported targets.
17.05 Define function-call frame layout requirements.
17.06 Define stack pointer restoration requirements.
17.07 Define frame-pointer usage policies.
17.08 Define stack overflow handling requirements.
17.09 Define stack probing requirements.
17.10 Define dynamic stack allocation constraints.
17.11 Define maximum stack-allocation contracts.
17.12 Define stack lifetime boundaries.
17.13 Define temporary object placement.
17.14 Define stack cleanup during supported exception unwinding.
17.15 Define tail-call eligibility requirements.
17.16 Define stack usage information for memory-growth verification.
17.17 Support freestanding custom stack initialization.
17.18 Support interrupt-safe stack policies.
17.19 Prevent returning references to expired stack storage.
18.01 Define the minimal native allocator interface.
18.02 Define allocation size and alignment arguments.
18.03 Define explicit allocation-failure behaviour.
18.04 Define reallocation contracts.
18.05 Define explicit release contracts.
18.06 Define allocation provenance metadata requirements.
18.07 Define ownership-aware native allocation wrappers.
18.08 Define hosted platform allocator integration.
18.09 Define freestanding allocator replacement.
18.10 Define allocation-free runtime capabilities.
18.11 Define deterministic destructor invocation.
18.12 Define automatic and manual allocation coexistence.
18.13 Define optional reference-counted ownership infrastructure.
18.14 Prohibit mandatory tracing garbage collection.
18.15 Define lightweight allocation-budget enforcement.
18.16 Define optional detailed allocation tracking.
18.17 Define runtime memory-safety failure handling.
18.18 Define zero-size allocation semantics.
18.19 Define allocator overflow checks.
18.20 Define native allocator ABI compatibility.
18.21 Prevent allocation by one incompatible runtime and release by another.
19.01 Define the Robix language memory-model requirements.
19.02 Define atomic load operations.
19.03 Define atomic store operations.
19.04 Define atomic exchange operations.
19.05 Define atomic compare-and-exchange operations.
19.06 Define atomic arithmetic operations.
19.07 Define relaxed memory ordering.
19.08 Define acquire memory ordering.
19.09 Define release memory ordering.
19.10 Define acquire-release memory ordering.
19.11 Define sequentially consistent memory ordering.
19.12 Define valid compare-and-exchange ordering combinations.
19.13 Define memory fences.
19.14 Define target-supported atomic widths.
19.15 Define atomic alignment requirements.
19.16 Define lock-free atomic capability queries.
19.17 Define fallback behaviour where native atomics are unavailable.
19.18 Distinguish volatile memory access from atomic synchronization.
19.19 Define memory-ordering mappings to LLVM operations.
19.20 Define restrictions on concurrent access to non-atomic memory.
19.21 Ensure the eventual ownership verifier can consume synchronization contracts.
20.01 Establish COFF object generation for Windows targets.
20.02 Establish PE executable generation for hosted Windows targets.
20.03 Establish PE dynamic-library generation.
20.04 Establish ELF object generation for Linux targets.
20.05 Establish ELF executable generation.
20.06 Establish ELF shared-library generation.
20.07 Establish native static archive generation.
20.08 Define .obj artifact naming for Windows.
20.09 Define .o artifact naming for Linux and applicable freestanding targets.
20.10 Define .exe executable naming for Windows.
20.11 Define extensionless Linux executable naming.
20.12 Define .dll and .so shared-library naming.
20.13 Define .lib and .a archive naming.
20.14 Define raw .bin output for applicable Bedrock projects.
20.15 Define .elf output for applicable freestanding images.
20.16 Define object architecture validation.
20.17 Define executable architecture validation.
20.18 Define binary format compatibility verification.
20.19 Define diagnostics for invalid or incompatible native artifacts.
21.01 Define external function symbol names.
21.02 Define internal function symbol names.
21.03 Define package-qualified native symbol identities.
21.04 Define class method mangling.
21.05 Define overloaded function mangling.
21.06 Define generic specialization mangling.
21.07 Define constructor symbol identities.
21.08 Define destructor symbol identities.
21.09 Define static-member symbol identities.
21.10 Define stable external C symbol names.
21.11 Support explicit native symbol names.
21.12 Define internal linkage.
21.13 Define external linkage.
21.14 Define weak linkage where supported.
21.15 Define native symbol visibility.
21.16 Define export and import contracts.
21.17 Prevent symbol collisions between independent packages.
21.18 Prevent symbol collisions between incompatible package versions.
21.19 Define native symbol demangling.
21.20 Define human-readable names in runtime call stacks.
21.21 Define ABI compatibility requirements for mangled symbols.
21.22 Define diagnostics for duplicate and unresolved native symbols.
22.01 Define static library generation requirements.
22.02 Define dynamic library generation requirements.
22.03 Define Windows import-library generation.
22.04 Distinguish Windows static and import libraries.
22.05 Define Linux shared-library loader identities.
22.06 Define exported Robix library APIs.
22.07 Define exported C-compatible APIs.
22.08 Define package-native artifact ownership.
22.09 Define target-specific native library discovery.
22.10 Define native library search paths.
22.11 Define runtime shared-library search requirements.
22.12 Define position-independent code requirements.
22.13 Define native library initialization behaviour.
22.14 Define native library shutdown behaviour.
22.15 Define cross-module ownership-transfer rules.
22.16 Define exception propagation restrictions across foreign libraries.
22.17 Define native runtime compatibility requirements.
22.18 Define static versus dynamic runtime linking policies.
22.19 Define native library version compatibility.
22.20 Prevent incompatible libraries from being silently loaded.
22.21 Define unused-function and section elimination requirements.
23.01 Evaluate LLD for Windows native linking.
23.02 Evaluate LLD for Linux native linking.
23.03 Evaluate appropriate freestanding linker support.
23.04 Select supported alternative system linkers where necessary.
23.05 Define COFF-compatible linker invocation.
23.06 Define ELF-compatible linker invocation.
23.07 Define target-specific linker arguments.
23.08 Define native object input ordering.
23.09 Define library search ordering.
23.10 Define static archive dependency resolution.
23.11 Define shared-library import resolution.
23.12 Define startup-object linking.
23.13 Define runtime-library linking.
23.14 Define entry-point symbol selection.
23.15 Define linker output filenames.
23.16 Define custom linker-script support for applicable targets.
23.17 Define custom section-placement support.
23.18 Define relocation processing requirements.
23.19 Define linker-map generation.
23.20 Define dead-section elimination.
23.21 Define whole-archive linking where explicitly requested.
23.22 Capture native linker diagnostics.
23.23 Translate native linker failures into structured Robix diagnostics.
23.24 Prevent incomplete or failed linking from being reported as successful compilation.
24.01 Define the hosted native executable entry point.
24.02 Define the relationship between the native entry point and Robix Main.
24.03 Define command-line argument initialization.
24.04 Define environment initialization.
24.05 Define hosted allocator initialization.
24.06 Define standard input and output initialization.
24.07 Define platform runtime initialization.
24.08 Define package initialization ordering.
24.09 Define global variable initialization ordering.
24.10 Define global constructor invocation.
24.11 Define application Main invocation.
24.12 Support top-level executable statement lowering.
24.13 Define application ExitCode handling.
24.14 Define raw integer application entry-point compatibility.
24.15 Ensure compiler-only raw integer exit warnings remain tool-specific.
24.16 Define startup failure handling.
24.17 Define startup memory accounting.
24.18 Prevent unnecessary initialization of unused package capabilities.
25.01 Define deterministic cleanup following normal Main completion.
25.02 Define global object destruction order.
25.03 Define package shutdown ordering.
25.04 Define final resource release.
25.05 Define the ExitCode numeric status.
25.06 Define associated exit-code name rendering.
25.07 Define associated exit-code message rendering.
25.08 Enable descriptive exit reporting by default for hosted console applications.
25.09 Define custom application exit-code catalogs.
25.10 Define configurable timing and summary display.
25.11 Define standard output and diagnostic stream boundaries.
25.12 Support disabling summaries for pipelines.
25.13 Define platform-specific process exit APIs.
25.14 Define Unix-like normal exit-status limitations.
25.15 Define Windows exit-status representation.
25.16 Define termination after unhandled exceptions.
25.17 Define termination after fatal memory-safety failures.
25.18 Define limitations of cleanup after forced termination or corrupted runtime state.
25.19 Prevent the interpreter and compiled application from displaying duplicate exit summaries.
25.20 Ensure the shell receives the actual numeric process exit status.
26.01 Define freestanding execution independently from hosted execution.
26.02 Support custom native entry-point symbols.
26.03 Support developer-defined startup routines.
26.04 Support developer-defined stack initialization.
26.05 Support developer-defined allocator initialization.
26.06 Allow programs without heap allocation.
26.07 Allow programs without a standard C runtime.
26.08 Allow programs without standard input or output.
26.09 Allow programs without hosted exception handling.
26.10 Allow programs without process exit reporting.
26.11 Support developer-defined panic handlers.
26.12 Support developer-defined memory-failure handlers.
26.13 Support custom linker scripts.
26.14 Support explicit memory-region placement.
26.15 Support startup assembly files.
26.16 Support raw machine-level binary output.
26.17 Support custom executable image formats where required.
26.18 Define initialization of data sections.
26.19 Define initialization of zero-initialized sections.
26.20 Define read-only memory section requirements.
26.21 Define interrupt-vector placement.
26.22 Define architecture-specific startup contracts.
26.23 Prevent accidental linkage to unavailable operating-system services.
26.24 Define foundational dependencies for Kernel, OS, BIOS, Driver, Bootloader and Firmware projects.
26.25 Keep target-specific boot protocols separate from the general Robix language.
27.01 Define native code section requirements.
27.02 Define read-only data section requirements.
27.03 Define initialized writable data sections.
27.04 Define zero-initialized data sections.
27.05 Define thread-local storage sections.
27.06 Define debug-information sections.
27.07 Define custom named sections.
27.08 Define section alignment.
27.09 Define section visibility and linkage.
27.10 Define section permission expectations.
27.11 Define executable versus writable memory restrictions.
27.12 Define custom address placement for freestanding sections.
27.13 Define ROM and RAM placement requirements.
27.14 Define virtual and load address distinctions.
27.15 Define section-retention attributes.
27.16 Define section removal during optimization.
27.17 Define linker-generated boundary symbols.
27.18 Define position-independent code.
27.19 Define position-independent executable requirements.
27.20 Define relocation models.
27.21 Define code-model compatibility.
27.22 Prevent hosted loader assumptions from being applied to arbitrary Bedrock images.
28.01 Determine supported assembler implementations.
28.02 Define integration with LLVM's assembly facilities.
28.03 Define external assembler invocation when necessary.
28.04 Define supported X64 assembly dialects.
28.05 Define supported ARM64 assembly syntax.
28.06 Define architecture selection for assembly sources.
28.07 Define conventional .asm and .s file handling.
28.08 Define inline Asm operation requirements.
28.09 Define input operands.
28.10 Define output operands.
28.11 Define register constraints.
28.12 Define register clobber declarations.
28.13 Define processor-flag clobber declarations.
28.14 Define memory-effect declarations.
28.15 Define ownership-effect declarations.
28.16 Define volatile assembly behaviour.
28.17 Define assembly control-flow restrictions.
28.18 Define architecture-specific instruction validation.
28.19 Define assembler-generated object emission.
28.20 Define assembly-only native function requirements.
28.21 Define custom prologue and epilogue restrictions.
28.22 Define disassembly integration.
28.23 Define assembly source-location diagnostics.
28.24 Document the trusted boundary for arbitrary native assembly.
29.01 Define direct native assembly execution through Robix.
29.02 Distinguish native execution from architecture emulation.
29.03 Require matching host CPU architecture for ordinary native instruction execution.
29.04 Validate executable-memory permissions.
29.05 Define native code-buffer ownership.
29.06 Define native code-buffer lifetime.
29.07 Prevent writable and executable memory from remaining unnecessarily combined.
29.08 Define instruction-cache synchronization where required.
29.09 Define assembly invocation calling conventions.
29.10 Define register input and output inspection contracts.
29.11 Define stack preparation for standalone assembly execution.
29.12 Define error handling for invalid assembly instructions.
29.13 Define hardware fault reporting where supported.
29.14 Define restrictions on privileged instructions in hosted programs.
29.15 Define assembly execution isolation requirements.
29.16 Define supported emulator integration boundaries.
29.17 Prevent claims of complete safety for arbitrary assembly.
29.18 Keep execution and emulation facilities outside the fundamental compiler kernel.
29.19 Assign the public execution infrastructure to Robix.Assembly.
30.01 Define C-compatible foreign function declarations.
30.02 Define foreign library selection.
30.03 Define explicit external symbol selection.
30.04 Define calling convention selection.
30.05 Define primitive argument marshalling.
30.06 Define aggregate argument marshalling.
30.07 Define native string encoding conversion.
30.08 Define native array and buffer passing.
30.09 Define raw pointer passing.
30.10 Define callback function declarations.
30.11 Define function-pointer lifetime requirements.
30.12 Define foreign opaque-handle representation.
30.13 Define borrowed native-resource contracts.
30.14 Define ownership-transfer contracts.
30.15 Define foreign allocator and release contracts.
30.16 Define native error-code translation.
30.17 Define foreign exception boundary restrictions.
30.18 Define callback failure propagation.
30.19 Define thread requirements for native callbacks.
30.20 Define native ABI compatibility verification.
30.21 Use a stable C-compatible bridge for necessary C++ interoperability.
30.22 Prevent unsupported C++ object layouts from entering the portable Robix ABI.
30.23 Assign public foreign interoperability infrastructure to Robix.Interop.
