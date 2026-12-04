# Native toolchain selection

Robix emits verified-source LLVM IR. The native emitter verifies the module and uses LLVM's C API to emit native machine objects. C++17 builds the seed, public drivers, and native platform adapter. CMake 3.20 or newer builds and tests the independent seed. Building the complete recovery chain uses the checkout's Python build driver. [LLVM 18.1.8 build and host requirements](https://releases.llvm.org/18.1.8/docs/GettingStarted.html)

The full bootstrap uses the matched LLVM 18.1.8 tools, C API headers and link libraries, and the matching LLVM shared runtime. The minimum seed-only compilers are Clang 18.1.8 on either host, MSVC 19.36 on Windows, and GCC 11 on Linux. The CMake seed links only the C++ standard library and operating-system facilities. The supported source-build profiles and tested combinations are recorded in the [native toolchain policy](../../Bootstrap/NativeToolchain.json).

| Host | Native environment | Linker and debugger |
| --- | --- | --- |
| Windows x64 | Clang targeting the MSVC ABI with the Windows SDK, UCRT, and MSVC standard library | LLD's COFF linker, with MSVC link available as an explicit project choice. CDB comes from Debugging Tools for Windows. |
| Linux x64 | Clang targeting GNU Linux with glibc and a C++17 standard library | Clang's GNU system linker by default. Select ELF LLD explicitly for projects or use it for native assembly. GDB 8.1 or later provides batch debugging. |

Use `llvm-ar` for archives, `llvm-readobj` for object and executable headers and dependencies, `llvm-objdump` for disassembly, and `llvm-dwarfdump` for DWARF inspection. Windows also supports the LLVM MASM assembler when installed. [LLD native linker documentation](https://releases.llvm.org/18.1.8/tools/lld/docs/index.html)

Run `python -B Bootstrap/Build.py toolchain-check --Policy` to read the policy. Run `toolchain-check --Bootstrap --Probe` through the same build driver to check version agreement and prove that the compiler, system headers, archiver, inspection tools, linker, and resulting executable work together.

Releases bundle Robix, Robixc, the seed and object emitter, and the Robix native runtime. Developers supply matching LLVM tools and the LLVM C shared library, platform linker and runtime, and optional inspection and debugging tools. Normal native Robix compilation and interpretation use the shipped executables and LLVM tools. C++ compilers, CMake, Python-based management commands, and LLVM headers are checkout or tooling dependencies. Native execution uses the platform CRT and explicit runtime memory management. The distribution audit checks the native dependency inventory. [Installation layout](Installation.md)
