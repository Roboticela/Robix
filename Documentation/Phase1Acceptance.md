# Phase 1 acceptance and Phase 2 handoff

The Phase 1 constitution is recorded in the ordered [Phase 1 requirements](../Phases/Completed.md). Those requirements and this acceptance record are the authoritative foundation for Phase 2. This record settles or defers the Phase 1 proposals and states how to verify the accepted principles. Acceptance defines the architecture. Production completeness and platform qualifications follow the implementation status in [Toolchain.md](Toolchain.md).

## Foundational decisions

| Decision | Status | Rule and reason |
| --- | --- | --- |
| Default variable mutability | Accepted | `Var` is immutable and `Mut Var` opts into mutation. Explicit mutation makes state and ownership easier to verify. |
| Default ownership | Accepted | Ownership is exclusive by default. Sharing is explicit and only incurs a cost when used. |
| Integer width | Deferred | Use explicitly sized types such as `Int32` and `UInt32` in Edition 1. Phase 2 must settle whether `Int` and `UInt` aliases exist and what they mean. |
| Native-sized integers | Accepted | `ISize` and `USize` follow the selected target's pointer width for sizes and address arithmetic. |
| Default class inheritance | Accepted | A class has at most one base class. A single base keeps object layout and dispatch tractable. |
| Interface implementation | Accepted | A type can implement multiple interfaces. Phase 2 specifies conformance and ambiguity rules. |
| Integer overflow | Accepted | Checked arithmetic is the default. Wrapping and saturating operations require an explicit choice. |
| Nullability | Accepted | Nullability is explicit. Access to a potentially null value requires verification or a checked operation. |
| Standard syntax imports | Deferred | The bootstrap uses explicit package imports. Phase 2 must define profile-driven syntax visibility before enabling implicit imports. |
| Semicolons | Accepted | Source statements require terminators where the grammar specifies them. The REPL accepts omission for supported unambiguous entries. |
| Exception support | Accepted | Verified unwinding and cleanup are architectural requirements. Keep the current bootstrap's built-in parsing until Phase 2 defines the boundary between syntax and kernel primitives. |
| Shared ownership | Accepted | Reference-counted sharing is opt-in, with weak references available to break cycles. Phase 2 defines the exact cycle restrictions. |
| Uncertain memory growth | Accepted | Require a static proof, an enforceable limit, or an explicit trusted contract. Strict configurations reject unresolved growth. |
| String representation | Deferred | Prefer UTF-8 owned strings and borrowed views. Phase 2 must specify their representation, lifetime, and validation. Bootstrap literals remain ASCII. |
| Generic implementation | Accepted | Prefer compile-time specialization for native performance. Phase 2 defines the semantics and which implementations can share code. |
| Exit-code reporting | Accepted | Hosted console execution reports typed exit status by default under its console policy. Machine-readable and quiet execution can select their own reporting mode. |
| Compiler warnings | Accepted | Advisory diagnostics may be configurable. Mandatory verification errors remain enforced. Phase 2 defines the warning controls. |
| Syntax extensions | Accepted | Extensions must be selected through explicit imports or a declared profile. Evaluation is declarative and bounded. |
| C++ bootstrap retirement | Accepted | Preserve the C++ seed as a documented recovery path. Promote self-hosted stages after they reproduce the required semantics and reach a fixed point. |

## Acceptance criteria in checklist order

| Item | Accepted contract and verification evidence |
| --- | --- |
| 25.01 | Every proposal from Phase 1 has a status, reason, and a next specification phase for any deferred decision. The decision table above is the register. |
| 25.02 | Robix is statically verified, native, general-purpose, and object-oriented. Procedural programs remain supported. [Edition 1 checks](../Tests/Edition1.py) exercise both styles and reject type errors. |
| 25.03 | The C++ seed builds the checked Robix bootstrap and successive stages reach the same native fixed point. [Full verification](../Bootstrap/Build.py) rebuilds from independent directories and compares hashes. |
| 25.04 | The naming policy defines casing, acronym handling, and spelling diagnostics. [Naming checks](../Tests/Naming.py) cover accepted and warned spellings. |
| 25.05 | `.rx`, `.test.rx`, and `.rxp` have active roles. `.rxu` and `.rx3d` are reserved. Dependency locks stay inside `.rxp`. [Format checks](../Tests/Formats.py) exercise the active and rejected paths. |
| 25.06 | Keep safety, data representation, and verified lowering in the [kernel](../Bootstrap/Include/Internal/Kernel.h). Put reusable capabilities and opt-in extensions in [packages](../Tests/PackageArchitecture.py). |
| 25.07 | Accept static typing, classes, explicit interfaces, and procedural functions. [Edition 1 checks](../Tests/Edition1.py) exercise dispatch and reject invalid uses. |
| 25.08 | Accept scoped ownership, deterministic destruction, and optional sharing. Programs require no tracing garbage collector. [Edition 1 checks](../Tests/Edition1.py) cover lifecycle and cleanup. |
| 25.09 | Accept mandatory safety checks and growth controls. [Edition 1 checks](../Tests/Edition1.py) reject invalid access, ownership and unbounded growth. |
| 25.10 | Native performance is a measured objective and hardware access is explicit and verified at the boundary. [Full verification](../Bootstrap/Build.py) exercises hardware contracts and runs the benchmark. |
| 25.11 | Compilation and interpretation share the verified frontend. [Testing checks](../Tests/TestingWorkflow.py) compare native and interpreted results and report verification independently. |
| 25.12 | The REPL uses shared verification and exposes terminal capabilities including color and machine-readable output. [Full verification](../Bootstrap/Build.py) exercises interactive behavior and diagnostic output. |
| 25.13 | Diagnostics carry stable codes, severity and source locations. Typed exit statuses preserve their operating-system values. [Diagnostic checks](../Tests/Diagnostics.py) and [exit checks](../Tests/ExitCodes.py) cover both. |
| 25.14 | Broad packages organize related APIs and distinguish available capabilities from reserved names. [Package checks](../Tests/PackageArchitecture.py) verify imports, visibility and quality metadata. |
| 25.15 | `.rxp` owns configuration and exact dependency pins. [Project checks](../Tests/ProjectManagement.py) exercise version resolution, integrity, graph scheduling and caching. |
| 25.16 | Test selection and verification scope are independent. Imported failures block affected tests. [Testing checks](../Tests/TestingWorkflow.py) verify selection, caching and dependency diagnostics. |
| 25.17 | Windows X64 and Linux X64 are the initial hosted targets. ARM64 remains planned. Application, Canvas, and Bedrock are distinct categories. [Platform checks](../Tests/PlatformWorkflow.py) verify selection and outputs on the current host. |
| 25.18 | Verified execution is the default. Explicit grants govern native, build and extension privileges. [Trust checks](../Tests/TrustWorkflow.py) exercise authorization, signatures and secret redaction. |
| 25.19 | `.rxu` and `.rx3d` stay outside the active implementation roadmap. [Format checks](../Tests/Formats.py) confirm that the toolchain rejects both reserved roles. |
| 25.20 | [Phase 2](../Phases/2.md) explicitly adopts this accepted foundation. The acceptance gate checks the handoff, completed checklist, and evidence references. |

## Phase 2 entry rule

Use these accepted principles when writing the formal grammar and semantics. Resolve the explicitly deferred decisions in Phase 2 before marking their corresponding semantics final. The acceptance criteria define verification targets and permit staged implementation. They do not certify execution on a host that the verification run did not exercise.
