# Edition 1 type expressions

A declaration can use a previously visible named type or a qualified package type in its annotation. The [package import rules](PackageImports.md) also apply in type positions. A parenthesized type has the same identity as its inner type. `Type Count = Int32;` creates a transparent alias. A named struct creates a distinct type. Alias targets are resolved at their declarations, so aliases may only refer to visible types. A public alias requires a publicly nameable target.

Generic type names take comma-separated type arguments inside angle brackets. The lexer emits consecutive `>` tokens individually, so nested forms can end in adjacent closing brackets. The parser recognizes shifts only in expression position. The generic function bound `Integer` checks the resolved argument type, including aliases.

`Function(Int32): Int32` is the callable signature supported by the bootstrap. Its argument and result can be written using aliases. `Ptr` is the opaque raw pointer type. `Ptr<T>` carries a concrete pointee type. `T?` gives eligible pointer, text, scalar, and copyable aggregate types a nullable representation. Raw access uses the `Unsafe` boundary and its checked intrinsics.

`Ref<T>` and `MutRef<T>` annotate shared and exclusive borrows in local binding and function parameter positions. The initializer or caller establishes the borrow. Borrow annotations are excluded from field and result positions.

`Array<T, N>` denotes a fixed-length value array with 1 to 1024 elements. Its constructor takes exactly `N` elements in order, each with type `T`. Element types include primitive scalars, enumeration values, pointers, and other fixed arrays. A nested array can contain up to 1024 scalar elements across all dimensions. `Robix.Language.Tuple2<First, Second>` provides a nominal pair with named fields. Import the type through the package's ordinary or selective import grammar.

`Type001` reports unresolved names and type mismatches. `Type004` reports invalid type constructions, unsupported type positions, and excessive nesting.
