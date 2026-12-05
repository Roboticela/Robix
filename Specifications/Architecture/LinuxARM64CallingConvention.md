# Linux ARM64 calling convention

Linux ARM64 uses AAPCS64 with the Linux GNU ELF data model. Fixed integer and pointer arguments use X0 through X7. Floating-point and short-vector arguments use V0 through V7 independently. Stack arguments start at the incoming aligned SP, with padding between slots when the argument alignment requires it. The public stack alignment is 16 bytes.

General scalar results use X0. Scalar floating-point and short-vector results use the first SIMD register. The callee preserves X19 through X29, SP, and the low 64 bits of V8 through V15. X16 and X17 can be used by linker veneers and procedure linkage code. Linux GNU treats X18 as caller-saved. Portable assembly should avoid it because other AArch64 platforms reserve it.

A nonhomogeneous C record passes in one or two eight-byte integer units when its size is at most 16 bytes. Larger records pass through a pointer to a caller-owned aligned copy. The Linux ARM64 cross profile selects LP64 C aliases and the target's unsigned plain char.

Homogeneous Float32 and Float64 records of up to four members use consecutive SIMD registers. If the bank cannot hold the complete argument, the record passes on the stack. The frontend records the Linux stack alignment on the homogeneous carrier and leaves allocation of the register bank to LLVM.

A result that is too large for the designated registers is stored in an aligned caller-owned slot. The caller passes its address in X8, independently of the eight regular integer argument registers.

Linux ARM64 variadic imports can use fixed C scalars followed by `...`. The compiler applies default promotions and retains the platform's independent integer and SIMD argument banks. A C callee can read the values through its ordinary va_list.

LLVM generates the 16-byte-aligned frame. Debug emission preserves X29 as the frame pointer and records the non-leaf save and restore of X29 and X30.

Hosted objects request asynchronous DWARF unwind tables. The ELF `.eh_frame` describes stack adjustment and saved return addresses so unwinders can recover the caller at instruction boundaries. Freestanding output follows the selected runtime's unwind policy.

`FunctionAddress(Name, Cdecl)` produces a C-callable adapter for a supported nonthrowing function. The adapter uses the target calling convention at the C boundary.

The native interop suite cross-compiles and links a Robix program with a Clang C provider and checks the resulting AArch64 ELF. On a Linux ARM64 host it also runs the linked program.

Use `target-layout --Target LinuxARM64 --Arguments Integer,Float64,Vector128` to inspect these rules. The target follows [AAPCS64](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst).
