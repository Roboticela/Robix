# C ABI data models

Windows uses LLP64. Linux and the initial ELF freestanding targets use LP64. Both have 32-bit int and 64-bit pointers. C long is 32 bits on LLP64 and 64 bits on LP64. C size_t and ptrdiff_t use USize and ISize. The standard aliases in Robix.Interop.CAbi resolve to the selected target's native scalar representation. Robix Int always means Int32.

Plain C char uses the target's default signedness. ARM64 Linux and bare-metal ARM64 use unsigned char, while Windows and x64 ELF use signed char. Windows wchar_t uses UInt16. x64 ELF uses Int32 and ARM64 ELF uses UInt32. C _Bool uses Robix Bool at a C call boundary. Use As for checked integer conversion and Robix.Core.Values.Logic for conversion between a Boolean and a byte.

Windows long double uses Float64. ELF x64 uses the x87 extended format and ELF ARM64 uses IEEE binary128. Use a C shim with scalar or pointer arguments when a library uses either extended format. An enum used across a C boundary requires a verified integer carrier. Declare the carrier in the Robix signature and use a C shim if the C enum's underlying type is unspecified or depends on build flags.

The compiler checks that an Extern declaration uses C-compatible scalars or address-space-zero pointers. Match each declaration to the vendor header and its compilation flags. Use StaticAssert with SizeOf and AlignOf for compile-time scalar checks. The target-layout command reports the C representation under CAbi, including its data model and scalar sizes and alignments.

The target models follow Microsoft's [C type specifiers](https://learn.microsoft.com/en-us/cpp/c-language/data-type-specifiers-and-equivalents?view=msvc-170), the [System V x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI/-/blob/master/x86-64-ABI/low-level-sys-info.tex), and [AAPCS64](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst). [CDataModel.py](../../Tests/CDataModel.py) verifies the registry against C declarations compiled with Clang.
