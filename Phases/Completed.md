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
