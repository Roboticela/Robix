# Linux x64 calling convention

The Linux x64 target uses LLVM's System V AMD64 C calling convention. Use an ordinary Extern declaration on this target or select SysV64 explicitly from x64. Integer and pointer arguments use RDI, RSI, RDX, RCX, R8, and R9. Floating and vector arguments use a separate sequence of eight vector registers, with XMM, YMM, or ZMM width selected by the argument type and target features.

Stack-passed arguments occupy aligned slots following the return address. The caller aligns the stack to at least 16 bytes. Stack-passed 256-bit or 512-bit vectors raise the requirement to 32 or 64 bytes. There is no Win64-style home area. Integer and address results use RAX, and scalar floating or vector results use the first vector result register.

Use `target-layout --Target LinuxX64 --Arguments Integer,Float64,Pointer` to inspect fixed argument locations and register preservation. The baseline callee preserves RBX, RBP, RSP, and R12 through R15. The baseline vector registers and the remaining general-purpose registers are caller-saved.

The compiler classifies a supported C struct argument in eight-byte units. Integer fields take precedence over floating fields in a shared unit. A record larger than two units, containing an unaligned field, or requiring unavailable registers is passed as a single stack argument. In-register units are lowered as separate typed operands, and a stack argument uses LLVM's by-value attribute.

A register-returned record uses the same unit classification. Its integer results use RAX and RDX and its floating results use XMM0 and XMM1. The compiler reassembles the returned units into the Robix record layout.

A memory-class result uses a hidden pointer to caller storage. That pointer occupies the first integer argument register, so only five remain for visible arguments. The backend returns the storage address in RAX according to the System V ABI.

System V C variadic imports use a fixed scalar signature followed by `...`. The compiler promotes narrow integers and single-precision floats, then emits a variadic LLVM call. LLVM records the vector-register count in AL for the callee's register save logic. Aggregate variadic arguments require a typed C shim.

Hosted Linux x64 makes 128 bytes below the stack pointer available as a red zone. LLVM can use that area for leaf-function temporaries that do not need to survive another call.

The compiler marks freestanding modules in LLVM metadata. The backend disables the red zone for those modules, for x64 bare-metal targets, and for x64 interrupt calling conventions. These frames keep temporary storage in space reserved by the function.

LLVM generates the prologue and epilogue and preserves any required nonvolatile state. Debug output retains RBP as the frame pointer on ordinary functions.

The hosted backend requests asynchronous unwind information for ordinary functions. LLVM emits the associated DWARF frame information in the ELF object's .eh_frame section.

Use `Unsafe(FunctionAddress(Callback, SysV64))` to generate a native-callable System V adapter for a fixed Int32 function. The adapter translates the caller's convention to the managed function's convention. It carries no closure state and cannot propagate a checked Robix exception through a C caller.

The [System V AMD64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI/-/blob/master/x86-64-ABI/low-level-sys-info.tex) defines the C convention. [SystemVCallingConvention.py](../../Tests/SystemVCallingConvention.py) calls a C function through the explicit SysV64 convention and links the same Robix program against a Linux-target C object. The resulting ELF runs directly on Linux x64 and was also checked under x86-64 CPU emulation.
