# Edition 1 examples

Compile with `Robixc` or interpret with `Robix`. To see the greeting, run `Robix Examples/HelloWorld.rx --ExitReport Always`. The deliberately rejected example can be checked with either tool's `--Verify` option.

| Example | Specification contract | Expected result |
| --- | --- | --- |
| `HelloWorld.rx` | Hosted `ExitCode` entry and an application exit-message override | Prints `Hello, world!` with exit reporting enabled and returns zero |
| `Bootstrap.rx` | Function calls, branches, and local initialization | Returns 42 |
| `Functions.rx` | Generic functions, callable values, and an imported helper | Returns 42 |
| `ObjectExitCode.rx` | Class construction, typed bindings, and a method call | Returns 7 |
| `ExitStatus.rx` | Raw integer application status and compiler warning `Exit001` | Returns 42 |
| `Ownership.rx` | Automatic cleanup, manual release, and explicit borrow termination | Returns zero |
| `Rejected/MemoryLeak.rx` | Missing manual release | Reports `Ownership002` |
| `Rejected/AllocationInLoop.rx` | Repeated allocation violates an explicit `NoAllocation` contract | Reports a memory-effect error |
| `BoundedMemory.rx` | Arena reset reuses capacity across loop iterations | Returns 42 under `--StrictGrowth` |
| `ResourceCleanup.rx` | A typed exception disposes of the `Using` resource before its handler runs | Returns 42 |
| `CustomExitCode.rx` | An application catalog and one portable custom status | Returns 16 |
| `Bootstrap.test.rx` | Test-source selection and separate verification and execution | Passes |
| `Bootstrap.rxp` | Declarative project entry and test association | Builds or tests the selected source |

`Documentation/Specification/Conformance.json` associates positive and negative grammar examples with stable production identifiers. `Bootstrap/Build.py specification-check` checks that registry. The full verification workflow additionally runs the behavioral conformance cases against `Robixc` and `Robix`.
