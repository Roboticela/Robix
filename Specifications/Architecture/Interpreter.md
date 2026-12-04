# Robix interpreter architecture

The [Robix entry point](../../Bootstrap/Source/Interpreter/Main.cpp) sends source files and REPL submissions through the [shared verified frontend](../../Bootstrap/Source/Shared/VerifiedFrontend.cpp). The [execution backend](../../Bootstrap/Source/Interpreter/Execution.cpp) verifies LLVM IR before preparing it for the interpreter and again after interpreter-specific rewrites. Reviewed IR takes the explicit `--RunIR --TrustIR` path. Ordinary source verification applies mandatory errors and leaves compiler-only warnings such as `Exit001` to Robixc.

The [REPL](../../Bootstrap/Source/Interpreter/Repl.cpp) owns submitted declarations, scalar values, and persistent cells. It commits a declaration after verification and updates stored values after evaluation succeeds. `:Drop`, `:Reset`, and session termination release persistent cells. `:Memory` reports retained payload bytes and the frontend's memory estimates. Payload bytes exclude container overhead and temporary execution storage. The [interpreter runtime](../../Native/Runtime/InterpreterMemory.c) tracks reserved blocks in the bounded Windows heap.

Use `Robix Program.rx --Debug` to identify the original source, inspect volatile accesses, and receive source locations and call frames when execution reports a runtime fault.

| Command | Managed workflow |
| --- | --- |
| `Robix Test Project.rxp --Function Name` | Verify and execute the selected tests through the shared dependency-aware runner. |
| `Robix Assembly Program.s --TrustedAssembly` | Run reviewed assembly using the native toolchain or an explicitly selected emulator. |
| `Robix Package List` | List built-in packages. The same command group accepts `Restore`, `Install`, and `Publish` with their managed arguments. |
| `Robix New Example` | Create a Console project or select an Application, Canvas, or Bedrock scaffold. See [Project templates](ProjectTemplates.md). |
| `Robix Task Project.rxp Generate --TrustBuild Project.rxp` | Run a declared task and its task dependencies. Use the managed build when a task depends on an artifact. |

Managed commands use Python and the existing project and package workflows from the checkout or relocated installation. The [Robix-written prototype](RobixToolchain.md) exercises the shared bootstrap subset.
