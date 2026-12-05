# Linker integration

Hosted linking uses the Clang driver so the platform CRT and SDK retain their startup and default-library behavior. The managed driver prefers LLD. Windows uses `lld-link` with MSVC `link` as the supported fallback. Linux uses `ld.lld` with a compatible system ELF linker as fallback. Explicit managed linker settings use the existing project build trust boundary.

`Robixc --Linker LLD` requests LLD. `Robixc --Linker System` requests the platform linker. The native driver defaults to LLD on Windows and to Clang's system linker on Linux.

PE links use COFF arguments for entry points, import libraries, console subsystem selection, and maps. ELF links use ELF arguments for entry points, linker scripts, SONAMEs, and maps. Arguments that contain paths travel as individual arguments so spaces and commas are preserved.

Freestanding ELF assembly for a BareMetal target links directly with LLD and the target's ELF emulation. Freestanding applications supply an explicit entry and can pass `StartupObject` files. The linker places startup objects before the generated module, then supplemental objects, the hosted runtime when applicable, whole archives, regular archives, and shared libraries. Hosted applications use the normal CRT entry and the Robix runtime. Freestanding images omit both sets of hosted dependencies.

Library search prefers the target subdirectory within each declared directory. Static dependencies follow their users in link order. `LinkArtifact` can select a shared build artifact. Windows links its import library and stages the DLL, and ELF links the shared image and stages it by SONAME.

Outputs are linked under the requested filename in a temporary directory. ELF executable links support `LinkerScript`. Source-level `Section` declarations survive emission and allow the linker script to place named sections. The selected backend and linker resolve architectural relocations. Release and MinSize enable unused-section elimination. `WholeArchive` applies only to explicitly selected static archives and restores ordinary archive behavior after those inputs.

The tools capture linker output. Duplicate symbols, unresolved symbols, invalid relocations, and other link failures receive distinct Robix diagnostic codes. The native compiler renders those diagnostics in its usual text or JSON form. A failed linker, invalid artifact, or missing requested map prevents publication of the executable.
