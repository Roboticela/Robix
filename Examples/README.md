# Edition 1 examples

Compile with `Robixc` or interpret with `Robix`. To see the greeting, run `Robix Examples/HelloWorld.rx --ExitReport Always`. Check the deliberately rejected examples with either tool's `--Verify` option. Use `--StrictGrowth` for the unbounded collection example.

| Example | Specification contract | Expected result |
| --- | --- | --- |
| `HelloWorld.rx` | Hosted `ExitCode` entry and an application exit-message override | Prints `Hello, world!` with exit reporting enabled and returns zero |
| `Bootstrap.rx` | Function calls, branches, and local initialization | Returns 42 |
| `Functions.rx` | Generic functions, callable values, and an imported helper | Returns 42 |
| `InterfaceInheritance.rx` | An interface call dispatches to an override that also calls its base implementation | Returns 42 |
| `StructValues.rx` | Mutating a copied struct preserves the original value | Returns 42 |
| `GenericCollection.rx` | Bounded list and map literals and a copyable generic constraint | Returns 42 |
| `OperatorOverload.rx` | The built-in addition operator selects signed or unsigned arithmetic by operand type | Returns 42 |
| `ObjectExitCode.rx` | Class construction, typed bindings, and a method call | Returns 7 |
| `ExitStatus.rx` | Raw integer application status and compiler warning `Exit001` | Returns 42 |
| `Ownership.rx` | Automatic cleanup, manual release, and explicit borrow termination | Returns zero |
| `Rejected/MemoryLeak.rx` | Missing manual release | Reports `Ownership002` |
| `Rejected/AllocationInLoop.rx` | Repeated allocation violates an explicit `NoAllocation` contract | Reports a memory-effect error |
| `Rejected/UnboundedCollectionGrowth.rx` | A repeated collection append has no verified capacity or reset | Reports `Growth007` |
| `BoundedMemory.rx` | Arena reset reuses capacity across loop iterations | Returns 42 under `--StrictGrowth` |
| `ResourceCleanup.rx` | A typed exception disposes of the `Using` resource before its handler runs | Returns 42 |
| `CustomExitCode.rx` | An application catalog and one portable custom status | Returns 16 |
| `Bootstrap.test.rx` | Test-source selection and separate verification and execution | Passes |
| `Bootstrap.rxp` | Declarative project entry and test association | Builds or tests the selected source |
| `PackageSyntax.rx` | A selective syntax import activates the package's conditional alias in the Kernel profile | Returns 42 |
| `CustomOperator.rx` | An imported infix operator binds according to its declared precedence tier | Returns 42 |
| `InlineAssembly.rx` | x86 inline assembly declares its operands, condition-code clobber, and memory and ownership effects | Returns 42 when compiled for x86-64 |
| `ForeignFunction.rx` | An external name binds a Robix declaration to the native C `abs` symbol | Returns 42 when compiled and run natively |
| `SelectiveVerification/Project.rxp` | Function-scoped testing verifies only the selected test's dependency closure | `--Function Chosen` passes, and `--Function Other` reports `Type001` |
| `Interactive.txt` | The REPL retains a mutable owned cell across commands and releases it on demand | Displays 42 and `Int32`, then releases the cell |
| `Bedrock/Boot.rxp` | A freestanding kernel with no allocator defines an explicit native entry point | Builds a headerless image |

Run the selective example with `python -B Bootstrap/Build.py test Examples/SelectiveVerification/Project.rxp --Function Chosen`. Feed `Interactive.txt` to the standard input of `Robix --Json` to replay the REPL session. Build the Bedrock image with `python -B Bootstrap/Build.py build Examples/Bedrock/Boot.rxp`.

[Conformance.json](../Documentation/Specification/Conformance.json) assigns stable production identifiers to every source, manifest, and REPL transcript in this directory, including package and test support files. Run `python -B Bootstrap/Build.py specification-check` to check the assignments alongside the positive and negative grammar fixtures.
