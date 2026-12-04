# Native toolchain boundaries

The Robix contracts under `Source/Shared/Native` describe services without importing LLVM or OS types. `Native/Include` contains the C ABI used by the toolchain. `Native/LLVM` owns LLVM C API calls and resource disposal. `Native/Platform` contains the C++ process adapter and the platform runtime implementations. C++ bridge signatures stay inside the tool binaries.

| Boundary | Entry points and ownership |
| --- | --- |
| LLVM verification and object emission | `rx_llvm_object` borrows input and destination paths. A null destination requests verification only. The bridge disposes all LLVM resources before it returns. |
| Interpreter allocation | `rx_interpreter_malloc` transfers one allocation to the caller or returns null. Release with `rx_interpreter_free` in the same interpreter process. |
| Pinned memory | `rx_mem_pin` returns an owned handle or null. `rx_mem_pinned_data` borrows the address until `rx_mem_unpin` consumes the handle. |
| Startup and termination | The compiler emits the host C `main` signature and returns an integer status through the CRT. Hosted exit reporting uses `rx_RobixExitStart` and `rx_RobixExit`, with borrowed status strings. The interpreter terminates runtime traps through `rx_interpreter_trap`. Freestanding images declare their explicit entry symbol and platform termination. |
| Files and terminals | The driver owns file streams and child-process redirection. The Windows platform adapter selects binary input and enables console ANSI output. The POSIX adapter uses binary-transparent streams and terminal descriptors. Streams and OS handles remain private to their owners. |
| Threads and synchronization | Host subprocesses are joined by the process adapter. The reserved `NativeThreads` contract borrows an entry point and context through the lifetime of the thread. Start returns an owned thread handle or null. A successful join consumes the handle. `NativeSynchronization` borrows a platform synchronization handle for acquire and release. |
| Assembly | `Bootstrap/Assembly.py` invokes LLVM tooling to assemble or disassemble target machine instructions. Running an image follows the existing trust option and uses a child process. |
| Debugger | `Bootstrap/Assembly.py` adapts CDB and GDB through their command-line interfaces. The debugger owns the debug session and process handles. |

The C ABI uses the target C calling convention, explicitly `__cdecl` on MSVC. Integer return values and pointers cross the boundary. C++ containers, streams, exceptions, and LLVM handle types stay private to their implementations.

Host-specific binaries and runtime IR are stored under target-qualified directories. Runtime archives also use target-qualified filenames. The architecture header recognizes x64 and reserves ARM64 target identities independently of platform support.
