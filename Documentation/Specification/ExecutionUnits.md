# Edition 1 applications, tests, and configuration

## Application entry and status

An ordinary hosted application declares `Function Main(): ExitCode` or `Function Main(): Int32`. Both forms accept zero parameters or one `Arguments` parameter. `--Script` lowers top-level statements to an `Int32` entry point. An executable cannot contain both script statements and an explicit `Main`. `Robixc` warns with `Exit001` for an application that returns a raw integer. The interpreter and ordinary integer helper functions omit that warning.

A hosted application can provide its entry point as a public `Static Function Main()` on a concrete class. The method follows the same result and parameter rules as top-level `Main`. The native entry wrapper invokes the method directly. A second static class entry point or a top-level `Main` in the same application reports `Unit004`.

`Function Main(args: Arguments): Int32` receives the application arguments in order, excluding the executable or source name. `CommandArgumentCount(args)` returns an `Int32` count. `CommandArgumentAt(args, index)` returns a read-only `StringView` and checks the zero-based index. Pass arguments after `--` when invoking `Robix`. Freestanding entry points retain their target-specific calling contract.

`ExitCode` has `Code`, `Name`, and `Message` members. Import `Robix.Core` for the built-in entries or declare an `ExitCatalog` for application-specific entries. The compiler checks portable and platform-specific ranges and rejects duplicate statuses. `ExitMessage Catalog.Member = "message";` overrides one message for the application. Normal scope cleanup completes before the exit wrapper renders the selected message and returns the numeric status to the host. An unhandled exception or panic follows fatal termination. Freestanding entry points use an `Int32` result without hosted exit reporting.

## Test sources

A `.test.rx` file is a separate compilation unit. It contains ordinary Robix source and may begin with `// TestFor "Source.rx"` followed by an optional `Function`, `Class`, or `Method` association. A test may use a source sibling or declare its source explicitly. Test inputs are excluded from production linking. A subject's `Main` becomes `SubjectMain` in the test unit, leaving the test its own entry point.

`Test { ... }` declares a case in a hosted test file. The runner executes cases in declaration order and reports the first nonzero return. A case that reaches the end of its block succeeds. Test declarations supply the suite entry point. Kernel-profile test files import `Test` from `Robix.Language.Testing`.

`Test "returns the total" { ... }` names a case. Names must be nonempty, unique within the test file, and at most 128 bytes. The runner includes the case name in runtime diagnostic traces.

An optional leading `Input { ... }` block prepares a test. Its top-level bindings remain available to the case, and owned resources follow the case's lexical cleanup. The input block must complete normally.

`Processing { ... }` follows any input block and runs the operation under test. It can refer to input bindings, and later test statements can use values it introduces. Each case can have one input and one processing block in that order.

`Expect { predicate; ... }` is the final test block. It evaluates one or more `Bool` assertions in order. The first false assertion reports `TestExpectationFailed` and fails the case after cleanup. A case succeeds when all assertions are true. Kernel-profile test files import `Expect` from `Robix.Language.Testing`.

`Expect { Error(result, expected); }` requires a failed `Recoverable.Result<T,E>` or `Recoverable.ResultVoid<E>` with an error equal to the expected value. A successful result or a different error fails the assertion.

`Expect { Exception(expected) { operation(); }; }` checks the enclosed block for the specified typed exception and compares its payload. It fails if the block falls through or the payload differs. The block follows ordinary exception cleanup rules.

A leading `// TestDiagnostic Severity Code` directive asserts one exact compiler diagnostic, such as `Error Type001`. Repeating a directive requires that many matching diagnostics. Missing expectations and unexpected errors fail verification. An expected error that prevents compilation finishes the test without execution.

`// TestNoLeaks` checks that system allocations made during a suite are balanced by releases after the suite's cleanup. The runner instruments allocation and release sites in the verified IR and checks the balance in both execution modes. The contract applies to allocations visible in that IR. A suite using opaque host memory services requires a different check.

`// TestHeapBytes count` bounds the peak live bytes of tracked system allocations. `// TestAllocations count` bounds the total number of successful system allocations, including allocations freed before the suite finishes. These can be combined with the stack limit in `TestBudget`. Instrumentation supports up to 4096 simultaneously live allocations.

A case can begin with `Setup { ... } Teardown { ... }` before its input and processing blocks. Setup runs once per case. Teardown registers after setup succeeds and follows the resource cleanup rules, including capture by value. It runs after assertions and on early exits once registered.

`Test "positive" (value: Int32 In [1, 2, 3]) { Expect { value > 0; } }` runs the case once per listed value, in order. Each input must be a constant scalar of the declared type. Each run gets its own setup, case bindings and cleanup. A parameterized case accepts 1 to 64 values.

The runner selects tests by path, associated declaration, or kind. Each selected test runs in its own temporary working directory, with a process timeout. `TestTarget` and `TestSkip` control execution for the applicable target or declared skip reason. A memory test enables strict growth verification and enforces `TestBudget` against tracked stack use. The runner records verification and execution separately. Dependency source is verified when required by the selected test. Unselected dependency tests do not execute.

## Bootstrap manifests

An `.rxp` file is declarative data. Its root is `Project`, `Package`, `Workspace`, or `Toolchain`, with a case-sensitive name and a configuration body. Properties take quoted strings. Nested blocks describe dependencies, resolution pins, targets, repositories, artifacts, and approved tasks. The role of each block defines its allowed fields and which fields may repeat. Unknown and duplicate singleton fields fail manifest parsing.

`FormatVersion = "1";` declares the manifest grammar version. Omission selects version 1. The separate `Version` property identifies the described project, package, workspace, or toolchain. It accepts canonical two- or three-component versions. Managed publication requires a three-component version matching the package source header.

A project can repeat `Source = "relative/File.rx";` to include supplemental units. They are verified in list order before the entry file and share application declarations. Their import preambles belong to their own units. Supplemental paths must identify distinct ordinary source files inside the project, and the entry point belongs to the `Entry` file.

The advanced `Compilation` and `Diagnostics` sections are reserved for Phase 49. The bootstrap reports that reservation when it encounters either section. It also rejects separate Robix compilation, parser, and diagnostic configuration sidecars.

`Entry` names the source unit and `DefaultTarget` selects a project target. Target and artifact blocks supply build and output settings. `Dependency` records a requested package version and can carry paired `Resolved` and `Integrity` properties. The integrity value is a SHA-256 digest. The managed resolver stores its exact pins and source aliases inside the `.rxp` manifest. Reading a manifest parses and validates data. Explicit build or task commands separately apply the configured actions.
