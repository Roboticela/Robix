# Windows x64 calling convention

The Windows x64 target uses LLVM's Windows C ABI for ordinary Extern declarations. A declaration can also select Win64 explicitly. Arguments share four register positions. Integer and pointer arguments use RCX, RDX, R8, and R9. Float32 and Float64 use XMM0 through XMM3 at the same positions. Additional arguments use consecutive eight-byte stack slots.

The caller reserves a 32-byte home area and aligns the stack to 16 bytes before calling. The return address occupies eight bytes at callee entry, so the first stack argument starts at offset 40 from the entry stack pointer. Integer and address results use RAX and scalar floating results use XMM0.

The calling-convention report lists the volatile integer registers and XMM0 through XMM5 separately from the preserved integer registers and low 128 bits of XMM6 through XMM15. Query a signature with `target-layout --Target WindowsX64 --Arguments Integer,Float64,Pointer`.

For a C-compatible struct parameter of size 1, 2, 4, or 8 bytes, the compiler transfers the struct bits as an integer of that width in the corresponding argument position. Other supported struct values are copied into a caller-owned temporary aligned to 16 bytes and the caller passes the address. Declare the Robix struct with the same field layout and packing as the C declaration.

Small C structs of the same supported sizes return through the integer result register. Larger structs use an aligned result slot supplied by the caller. The compiler passes its address as the first argument with LLVM's struct-return attribute, shifting the visible arguments.

A fixed scalar Extern signature can end with `...` to call a C variadic function. The compiler promotes Float32 to Float64 and integers narrower than 32 bits, including Bool, to Int32. It emits an LLVM variadic call so that Win64 also places register floating arguments in the corresponding integer registers. Variadic aggregate arguments require a typed C shim.

`CallNative` accepts an opaque address of a fixed unary Int32 function using the host convention. On Windows x64, `FunctionAddress` accepts declarations with the default or explicit Win64 convention when their signatures match. It rejects variadic and incompatible conventions. The Unsafe caller is responsible for matching the signature when the address comes directly from a native provider.

LLVM generates the Windows x64 prologue and epilogue, preserving the stack and nonvolatile registers as required by the selected frame. Debug output retains a frame pointer on ordinary functions. The backend requests unwind tables for ordinary Windows x64 functions. LLVM records the non-leaf frame setup and saved registers in COFF unwind data, including the .pdata and .xdata sections.

The backend uses a 4,096-byte stack probe interval for Windows x64. LLVM emits the native `__chkstk` prologue call when required by the frame allocation. The fixture verifies the relocation and executes a call with an 8 KiB local buffer.

For a Robix callback, FunctionAddress emits a native-callable adapter for a fixed `Int32 -> Int32` signature. It has a stable address and carries no captured environment. Callback functions cannot use a checked Throws signature or unwind through the C caller.

The [Microsoft x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) defines the layout. [The Windows calling convention fixture](../../Tests/WindowsCallingConvention.py) invokes a C function with mixed arguments and an assembly function that reads the incoming stack and writes the caller-provided home area.
