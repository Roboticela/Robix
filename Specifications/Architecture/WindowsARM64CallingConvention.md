# Windows ARM64 calling convention

The Windows ARM64 target uses LLVM's classic ARM64 Windows C ABI. Fixed integer and address arguments use X0 through X7. Floating and short-vector arguments use a separate bank, V0 through V7, with the corresponding scalar or vector width. The caller places spilled arguments in aligned slots starting at the incoming stack pointer. SP is 16-byte aligned at a public call boundary. Integer and address results use X0 and scalar floating or short-vector results use the first SIMD register.

The platform reserves X18 and uses X30 as the link register. X19 through X29 and SP are preserved. The low 64 bits of V8 through V15 are also preserved. Query fixed argument locations with `target-layout --Target WindowsARM64 --Arguments Integer,Float64,Pointer`.

C structs that use the integer argument class occupy one eight-byte unit up to eight bytes and two units up to sixteen bytes. Larger structs pass by address after the caller makes an aligned copy. The recovery compiler's freestanding `--AbiTarget WindowsARM64` path emits the matching triple and C lowering for cross-target verification.

A homogeneous floating-point struct contains up to four consecutive Float32 or Float64 members of the same type, including members from nested structs or arrays. The compiler preserves that homogeneity in LLVM so arguments and returns use successive SIMD registers when the ABI allows.

A Windows ARM64 variadic import accepts fixed scalar arguments and ends with `...`. The compiler applies C default promotions to the unnamed arguments and emits a variadic LLVM call. This makes the backend use integer registers and stack slots for floating arguments, including named floating arguments.

A nonhomogeneous struct result uses X0 or X0 and X1 when it fits. Larger C structs are written to a caller-owned result slot. LLVM places its address in X8, leaving X0 through X7 available for the visible arguments.

The backend uses a 4,096-byte stack probe interval. LLVM passes the allocation size in 16-byte units in X15 to the Windows ARM64 `__chkstk` helper when a frame requires probing.

The backend requests native unwind tables and preserves the X29 frame chain for non-leaf functions. LLVM emits the COFF .pdata entries and uses .xdata when the frame needs a full unwind record.

Native callbacks use the platform's fixed C signature. `FunctionAddress` creates a stable adapter for a concrete `Int32 -> Int32` function. Its argument and result use W0. Closures and checked throwing signatures cannot cross this callback boundary.

Floating-point and AdvSIMD support are part of the ABI baseline. Optional instruction sets such as CRC and LSE require target feature selection or a runtime-checked dispatch path. Selecting CRC changes available instructions without changing the calling convention.

The target follows Microsoft's [ARM64 ABI conventions](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170). The [interoperability fixture](../../Tests/WindowsARM64CallingConvention.py) links Robix and Clang ARM64 objects into a Windows executable. The executable passed under AArch64 CPU emulation.
