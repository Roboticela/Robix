# Edition 1 structs

`Struct Name { ... }` declares a nominal value aggregate. A struct can have immutable and mutable fields, computed or automatic properties, instance and static methods, and typed constructors. Package and member visibility follow the class declaration rules. Structs can implement interfaces but cannot inherit from classes. An interface receives a verified view for the duration of a call.

Struct assignment, argument passing, and return copy the value. `Copy(value)` makes a copy explicit. A mutable field can be updated through a mutable receiver without changing another copy. Nested structs contribute their complete value layouts. Structs are copyable in this model. Resource ownership and destructor declarations require classes or dedicated ownership bindings. Recursive by-value layouts are rejected.

Ordinary layouts use target ABI alignment and padding. `Packed Struct` aligns its fields at byte boundaries. `Padding N;` inserts explicit bytes. In a packed layout, `Offset N;` before a field inserts enough explicit padding to place that field at byte offset `N`. The compiler rejects overlaps and requires a known size for the preceding fields. Empty structs occupy zero bytes in the native aggregate layout. `SizeOf`, `AlignOf`, and `OffsetOf` report the emitted layout. A packed declaration supplies explicit storage layout without changing the native function calling convention.

Built-in equality and hashing recurse into logical fields and exclude padding. A struct's name remains part of its type identity even when another struct has the same fields.
