# Edition 1 primitive types

| Type | Representation and values |
| --- | --- |
| `Int8`, `Int16`, `Int32`, `Int64` | Signed two's-complement integers of the specified bit width. |
| `UInt8`, `UInt16`, `UInt32`, `UInt64` | Unsigned integers of the specified bit width. |
| `Int`, `UInt` | Transparent aliases for `Int32` and `UInt32`, independent of pointer width. |
| `Byte` | Transparent alias for `UInt8`. |
| `ISize`, `USize` | Signed and unsigned integers with the selected target's pointer width. |
| `Bool` | `False` and `True`; an LLVM `i1` with byte-addressable storage. |
| `Char` | Unicode scalar value stored in 32 bits. |
| `Float32`, `Float64` | IEEE binary32 and binary64, including infinities and NaN. |
| `Ptr`, `Ptr?` | Target-sized opaque addresses, with an explicit nullable form. |
| `String`, `StringView` | Immutable UTF-8 text and a read-only view of that text, represented by an address in the current bootstrap. |
| `Void`, `Never` | Function result types with no data representation. |

An integer of width `n` has the range −2ⁿ⁻¹ through 2ⁿ⁻¹−1 when signed, or zero through 2ⁿ−1 when unsigned. `Int32.Min` and the corresponding `.Min` and `.Max` members expose these bounds as compile-time values for every integer type. Edition 1 supports widths through 64 bits and the two listed IEEE formats. Larger integers, binary16, and extended floating formats require a later edition or a software package type.

`Void` represents successful completion without producing a value. `Never` requires a concrete named function that cannot return normally. A `Never` function can terminate by panicking or invoking another `Never` function. A returning path produces `Type004`. The call is a terminating statement.

Integer bit widths, scalar values, and the fixed floating formats are language properties. The target ABI determines alignment, allocation size, and pointer width. `SizeOf(T)` and `AlignOf(T)` use the emitted target layout. The bootstrap supports the currently configured native target and therefore uses its pointer width for `ISize` and `USize`.

Class declarations provide identity and support `SameObject`. Edition 1 exposes class values and their explicitly implemented interfaces. It has no universally assignable `Object` type. Primitive values remain unboxed. An integer's `IsZero()` method compares its primitive representation directly with zero.

`StringView("text")` creates an immutable view of a UTF-8 literal. `StringView(text)` accepts a `String` and shares its bytes. Robix text constructors in the bootstrap create immutable static storage. The view carries no ownership or allocation. The terminator is part of the storage representation, and embedded NUL is rejected in text literals. The kernel supplies these representations, bounds, and primitive operations. Packages such as `Robix.Core` supply reusable APIs and exit catalogs through ordinary imports.
