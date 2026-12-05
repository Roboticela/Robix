# Native libraries

The compiler emits deterministic static archives containing target-compatible relocatable objects. A shared library is a hosted image with a native export surface. On Windows, the linker generates an import archive when the DLL has exports. Static and import archives use the same file extension on Windows, so their contents are verified against the declared role.

An ELF shared library records its loader identity in `DT_SONAME`. Generated libraries use the output basename as their identity. A package that supplies a shared library declares the same identity in its loader record.

Public Robix APIs preserve their mangled native names and package ABI identity. C-compatible functions use `@Export` or `@ExternalName` and the native calling convention. Local implementation symbols remain outside the external API.

Package native artifacts belong to the declaring package and are selected by exact target and role. Published packages carry their native payload bytes in the package integrity record. For named archives, the compiler looks next to the entry source, then in explicit `LibraryDirectory` paths in order. Each location checks its target-named subdirectory first. Windows import stubs associated with a package's bundled DLLs must name those DLLs. ELF consumers of bundled libraries use a path relative to the output image. Library objects use position-independent code so static archive members can be linked into shared libraries.

A hosted library can declare one `@LibraryInit` function and one `@LibraryShutdown` function. Both have the signature `Function(): Void` and are local to the library. The platform invokes initialization before exports can be called and shutdown during normal unload. A static archive's hooks participate when the linker extracts their member. Hooks follow platform loader restrictions and should complete without waiting on external work.

Foreign allocation transfer requires `TransferToNative` with `Move` and a `TakesOwnership` declaration. Standard cells use the shared system allocator contract. A contract can name a provider allocator and then accepts only an automatic owner created by that allocator. Foreign boundaries require nonthrowing APIs. Providers handle their own errors within the boundary or report them through return values.

Hosted outputs link the Robix runtime object into each image. Freestanding outputs use the configured startup and allocator without the hosted runtime. Shared Robix libraries export the native runtime ABI version. Native manifests can declare `RuntimeAbi` for their shared payloads. The build checks that claim against the payload and the toolchain and checks version markers whenever they are present.

An ELF library can use a versioned name such as `libProvider.so.3`. A Windows DLL uses its exact loader basename. The build checks machine, role, loader identity and runtime ABI before staging shared dependencies. The selected files are placed beside their consumer.

Release and MinSize remove unused internal functions through LLVM and enable linker section elimination. On ELF, generated functions receive separate sections when they lack an explicit placement. Public library entry points and load and unload hooks survive elimination.
