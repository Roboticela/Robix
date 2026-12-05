# Standard target registry

`platforms` lists canonical PascalCase names and target descriptors. Use the registered name in manifests. Command-line target selection also recognizes compatible LLVM triple spellings, including optional vendors and MSVC version suffixes. A different ABI, such as Linux musl, needs its own registry entry. [LLVM target triple reference](https://releases.llvm.org/18.1.8/docs/LangRef.html#target-triple)

| Target | Environment | ABI | Objects and executables | Backend status |
| --- | --- | --- | --- | --- |
| WindowsX64 | Hosted | MSVC | COFF and PE32+ | Initial |
| WindowsARM64 | Hosted | MSVC | COFF and PE32+ | Planned |
| LinuxX64 | Hosted | GNU | ELF and ELF64 | Initial |
| LinuxARM64 | Hosted | GNU | ELF and ELF64 | Planned |
| BareMetalX64 | Freestanding | SysV | ELF and ELF64 | Planned |
| BareMetalARM64 | Freestanding | AAPCS64 | ELF and ELF64 | Planned |

The registered targets use 64-bit pointers and little-endian byte order. The x86-64 baseline includes SSE2. AArch64 uses the A64 instruction set. Listed processor extensions are capability names. The registry does not enable them automatically. Windows records static archives, import libraries, and DLLs. Linux records static archives and shared objects. Bare-metal targets record static archives and have no platform loader. [PE and COFF reference](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)

DWARF is the debug-information format used by the current native pipeline. CodeView and PDB are recorded as planned Windows formats. Hosted descriptors identify the platform runtime, compatible linkers, and external SDK or sysroot. Bare-metal descriptors call for a project entry point, startup code, and memory layout, with LLD as the ELF linker.

The matching native host reports `Operational`, including Windows ARM64 and Linux ARM64. On other hosts, an initial backend reports `HostOnly` and a planned backend reports `Planned` even when the distribution contains its target identity and cross-toolchain reference. `Installed`, `Configured`, `Reserved`, and `Omitted` in the release inventory describe packaged support. Trusted assembly can emit an object for a planned target without enabling hosted cross-compilation there.

The registry is maintained in [Targets.py](../../Bootstrap/Targets.py). Add a descriptor to register a future architecture or operating system. Duplicate canonical triples and invalid names are rejected without changing the language grammar.
