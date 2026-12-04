# Robix-written toolchain

| Location | Responsibility |
| --- | --- |
| [Compiler.rxp](../../Source/Compiler.rxp) and `Source/Compiler` | Entry point for the Robix-written translator. |
| [Interpreter.rxp](../../Source/Interpreter.rxp) and `Source/Interpreter` | Entry point for the interpreter prototype. Its runner lowers checked C to LLVM IR and executes it through the existing LLVM interpreter. |
| [Robix.Compiler](../../Source/Shared/Robix/Compiler.rx) and [Frontend.rx](../../Source/Shared/Robix/Compiler/Frontend.rx) | Reusable compiler algorithms, tokenization, parsing, and translation for the bootstrap subset. The source bundle removes the local package header for the flat seed grammar. |
| [Runtime.rxp](../../Source/Runtime.rxp) and `Source/Runtime` | Robix text helpers and declarations for the bootstrap host services. |
| [Input.rx](../../Source/Tools/Input.rx) | Development input validation for the shared translator. |
| [LLVM.rx](../../Source/Shared/Native/LLVM.rx) and [Platform.rx](../../Source/Shared/Native/Platform.rx) | Robix interface boundaries for native verification, object emission, and host capabilities. |

The development manifests live at the `Source` root so that ordered shared sources and each role's entry stay inside the project tree. Both roles load the same runtime, tools, and shared frontend sources before their respective entry points. Source files use `.rx`, implementation tests under `Source/Tests` use `.test.rx`, and project metadata lives in `.rxp`.

The [C++ bootstrap](../../Bootstrap/README.md) remains the recovery path and supplies the production Edition 1 frontend. LLVM C bindings and the host runtime still provide native object emission, platform integration, and execution. The Robix-written compiler and interpreter exercise the shared bootstrap subset. Native interface implementations can move behind the reserved boundaries as the Robix implementation grows.

Run `python -B Bootstrap/Build.py robix-toolchain-layout` to verify manifests, file roles, and shared frontend ownership. After a bootstrap build, run either prototype on an ordinary `.rx` file in the shared subset:

```text
python -B Bootstrap/Build.py robix-toolchain Compiler Program.rx
python -B Bootstrap/Build.py robix-toolchain Interpreter Program.rx --Frontend SelfHost
```

The compiler command writes checked C to standard output. The interpreter command executes the program and returns its status. Select `--Frontend Seed` or `--Frontend SelfHost` to change how the Robix-written tool executable itself is built.

The public [Robixc entry](../../Bootstrap/Source/Compiler/Main.cpp) coordinates the shared frontend and a [native pipeline](../../Bootstrap/Source/Compiler/NativePipeline.cpp). Its native options live with the [compiler driver](../../Bootstrap/Source/Compiler/Options.cpp). Robixc can emit verified LLVM IR, an object, an executable, a static archive, or a shared library. `--DebugInfo` records source files and named function declarations in DWARF. `--RawExitWarning Off` suppresses `Exit001` while retaining mandatory verification.
