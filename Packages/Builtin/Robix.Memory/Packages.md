# Standard Robix packages

`Bootstrap/Build.py packages` lists the available packages and the domains reserved for later implementation. The build installs the available sources alongside `Seed`, `Robix`, and `Robixc`. The `Robix` namespace is reserved for these bundled sources.

## Robix.Core

Import `Robix.Core` for the standard `ExitCode` values, `Option<T>`, and foundational value helpers. `Robix.Core.Values.Integers` provides `NonNegative` and `Sign` for `Int32`. `Robix.Core.Values.Logic` provides `All` and `Any` for `Bool`.

## Robix.Language

Import `Robix.Language` syntax for `When`, `RepeatWhile`, `Writable`, `Define`, `Choose`, the `IncludesFlags` operator, and the `For`, `Repeat`, `Loop`, and `Do` forms. These forms use the kernel's checked declarations, expressions, and control flow. `[AllocationFree]` checks transitive allocation effects, and `[Predicate]` requires a `Bool` result. The package also exports `Tuple2<First, Second>`.

## Robix.Memory

Import `Robix.Memory` for safe storage helpers. `Robix.Memory.Managed.Cells.Add` updates a scope-owned cell and releases it before returning. `Robix.Memory.Managed.Buffers.SumPair` uses a fixed-size, bounds-checked buffer. Both return plain values whose lifetimes are independent of the underlying storage.

## Package authors

A managed source begins with a qualified package identity, a version, and the supported language edition.

```robix
Package Acme.Measurements Version "1.2.0" Edition "1";
Namespace Temperature {
    Module Celsius {
        Function InDegrees(value: Int32): Int32 { Return value; }
    }
}
```

Declare the entry and matching version in a `.rxp` manifest. Run `python Bootstrap/Build.py publish Measurements.rxp --Repository Packages` to verify the source and install `Packages/Acme/Measurements.rx`. Pass its repository directory with `--PackageRoot` when compiling or interpreting. Publishing rejects an existing identity in the same repository.

An import can request an exact version or a compatible version such as `Import Acme.Measurements Version "^1.2.0";`. Compatibility stays within the current major version for versions at or above 1.0.0. For 0.x it stays within the minor version, and 0.0.x requires the same patch. Each repository supplies one installed version per identity. Legacy flat packages keep their unqualified imports.

Use the [package and import specification](../../../Documentation/Specification/PackageImports.md) for selective imports, aliases, syntax activation, and multi-file package layout.

Managed modules expose qualified names such as `Acme.Measurements.Temperature.Celsius.InDegrees(42)`. Within the package, declarations can use their enclosing namespace or module. Managed packages explicitly import dependencies by qualified name.

A managed syntax extension declares `Extension Contract(NoAllocation, NoOwnership);` at the package root. Function aliases and operators use scalar value signatures and pass transitive allocation verification. Validators are declarative compiler checks. `StackLimit` requires `Extension Privileged;` and an explicit `--TrustPackage` for the exact package name. Mandatory kernel safety checks apply to every package.

## Verification and benchmarks

Each available package manifest identifies its tests, strict memory checks, and native benchmark. Run `python Bootstrap/Build.py package-check Packages/Builtin/Robix.Core/Robix.Core.rxp --Rounds 3` and use the matching qualified directory for the other packages. Memory checks use an 8192-byte tracked stack budget. The benchmark reports median end-to-end process time for each workload.
