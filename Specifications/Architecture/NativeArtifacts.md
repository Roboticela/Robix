# Native artifacts

Windows targets generate COFF relocatable objects, PE32+ executables and DLLs, and COFF archives. Linux targets generate ELF relocatable objects, executables and shared objects, and ELF archives. The registered targets support the x64 and ARM64 encodings through LLVM.

Default objects use `.obj` on Windows and `.o` on ELF targets. Hosted executables use `.exe` on Windows and no extension on Linux. Shared libraries use `.dll` or `.so`, and static archives use `.lib` or `.a`. A freestanding ELF executable uses `.elf`. Raw output uses `.bin` and contains the linked image's initialized loadable bytes.

Trusted assembly can produce objects, archives, executables and shared libraries for a selected target. Freestanding raw output requires an explicit entry point and a linker configuration without a dynamic loader.

`verify-artifact --Target Target --Kind Kind` checks the binary headers and target architecture. Validation distinguishes relocatable objects, executables, shared libraries, and self-contained archives, including Windows import archives. Archive members must match the selected target. Link checks also accept LLVM bitcode carrying a compatible target. The compiler validates ordinary link inputs and native outputs before publishing the output.
