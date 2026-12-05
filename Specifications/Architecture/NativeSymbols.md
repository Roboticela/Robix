# Native symbols and linkage

An `Extern Function` uses the target C ABI. Its default symbol is `rx_` followed by the declaration name. `@ExternalName("Symbol")` selects an exact native name. The linker applies any object-format decoration required by the target.

An ordinary application function uses the `Robix.` prefix. The hosted entry wrapper uses `main`. Package-qualified names preserve their namespace hierarchy. Class methods and static methods use the declaring type name and member selector.

Additional overloads encode their canonical parameter types in declaration order using length-prefixed components. Reordering overload declarations preserves their symbols. Materialized generic types use the same encoding for type arguments. An erased generic function has one implementation symbol.

Constructors use local symbols qualified by owner and constructor position. Destructors, derived destructor bodies, and unwind entries use distinct local symbols qualified by the declaring type.

`@Export Function` exposes a C-callable entry under the declaration name. `@ExternalName("Symbol") Function` exposes the same kind of entry under an exact native name. Both retain a Robix function and emit a C ABI adapter for fixed scalar or pointer parameters and scalar, pointer, or Void results.

`@Internal` restricts a function to its object. Private declarations and functions embedded from source packages are also local. Unqualified public application functions keep their external Robix symbols. `@Weak` permits a strong ELF definition to override an application function. `@Hidden` gives an ELF function external linkage within the image and hides it from the dynamic export surface. These attributes produce a diagnostic on PE targets.

Public functions in a separately compiled package encode the length of the package's qualified name and its ABI version family. The package boundary distinguishes a nested package from a namespace with the same spelled path. Versions at or above 1.0.0 share the major-version ABI family. Versions below 1.0.0 follow the resolver's stricter minor or patch compatibility rules.

Managed binary declarations and eligible package definitions also encode their canonical parameter and result types. The linker checks the target, managed ABI version, native name, and LLVM signature. ABI version 3 introduces these names. Rebuild precompiled Robix packages for ABI version 3.

`Robixc --Demangle symbol` displays supported managed symbols as readable names with type arguments or signatures. Runtime call stacks and debug information use source-facing names. The LLVM debug symbol also retains the linkage name.

Duplicate source-level native names and duplicate managed binary definitions produce `Native002`. An unresolved or incompatible native definition produces `Native005` together with the native linker or signature details.
