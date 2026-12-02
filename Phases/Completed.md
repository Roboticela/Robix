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
09.07 Establish exclusive ownership as the proposed default.
09.08 Support explicit ownership transfer.
09.09 Support borrowed and mutable borrowed references.
09.10 Support deterministic destruction and resource cleanup.
09.11 Support stack, heap and static storage.
09.14 Support raw pointers and direct memory addressing.
09.15 Support explicit conversion between automatic and manual ownership.
09.21 Prevent unnecessary heap allocation for value-oriented data.
