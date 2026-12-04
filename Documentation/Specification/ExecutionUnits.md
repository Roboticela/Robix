# Edition 1 applications, tests, and configuration

## Application entry and status

An ordinary hosted application declares `Function Main(): ExitCode` or `Function Main(): Int32`. Both forms take zero arguments. `--Script` lowers top-level statements to an `Int32` entry point. An executable cannot contain both script statements and an explicit `Main`. `Robixc` warns with `Exit001` for an application that returns a raw integer. The interpreter and ordinary integer helper functions omit that warning.

`ExitCode` has `Code`, `Name`, and `Message` members. Import `Robix.Core` for the built-in entries or declare an `ExitCatalog` for application-specific entries. The compiler checks portable and platform-specific ranges and rejects duplicate statuses. `ExitMessage Catalog.Member = "message";` overrides one message for the application. Normal scope cleanup completes before the exit wrapper renders the selected message and returns the numeric status to the host. An unhandled exception or panic follows fatal termination. Freestanding entry points use an `Int32` result without hosted exit reporting.

## Test sources

A `.test.rx` file is a separate compilation unit. It contains ordinary Robix source and may begin with `// TestFor "Source.rx"` followed by an optional `Function`, `Class`, or `Method` association. A test may use a source sibling or declare its source explicitly. Test inputs are excluded from production linking. A subject's `Main` becomes `SubjectMain` in the test unit, leaving the test its own entry point.

The runner selects tests by path, associated declaration, or kind. Each selected test runs in its own temporary working directory, with a process timeout. `TestTarget` and `TestSkip` control execution for the applicable target or declared skip reason. A memory test enables strict growth verification and enforces `TestBudget` against tracked stack use. The runner records verification and execution separately. Dependency source is verified when required by the selected test. Unselected dependency tests do not execute.

## Bootstrap manifests

An `.rxp` file is declarative data. Its root is `Project`, `Package`, `Workspace`, or `Toolchain`, with a case-sensitive name and a configuration body. Properties take quoted strings. Nested blocks describe dependencies, resolution pins, targets, repositories, artifacts, and approved tasks. The role of each block defines its allowed fields and which fields may repeat. Unknown and duplicate singleton fields fail manifest parsing.

`Entry` names the source unit and `DefaultTarget` selects a project target. Target and artifact blocks supply build and output settings. `Dependency` records a requested package version and can carry paired `Resolved` and `Integrity` properties. The integrity value is a SHA-256 digest. The managed resolver stores its exact pins and source aliases inside the `.rxp` manifest. Reading a manifest parses and validates data. Explicit build or task commands separately apply the configured actions.
