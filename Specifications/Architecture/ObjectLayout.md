# Struct, class and object layout

Struct and record storage follows field declaration order. The compiler uses the same ordered list to construct values, select members, and define the LLVM aggregate type.

Sequential struct layout aligns each field to its native alignment and rounds the full size up to the aggregate alignment. Native compatibility also requires matching field types and representation on the selected target.

`Packed Struct` uses byte alignment. Any declared padding still occupies storage. A field can start at an address below its usual alignment, so the compiler uses byte-aligned field accesses.

In a packed struct, `Offset N;` places the following instance field at byte N and inserts padding as needed. The offset must fit within the supported range and follow all preceding storage, including the full size of a naturally aligned nested struct.

`[Align(N)]` sets a minimum alignment on stack buffers and mutable local variables. N must be a positive power of two no greater than 4096. Storage retains its natural alignment when it exceeds the requested minimum.

Nested structs are stored inline, with their own padding and size. A packed outer struct controls placement of the nested value without changing its internal layout.

`Array<T, N>` fields contain N contiguous elements inline. Each element starts one full allocation size of T after the previous one, including any trailing padding in T.

`NativeUnion` declares storage compatible with a C union of the same member layouts. Every member starts at zero. The alignment is the maximum member alignment, and the size is the maximum member size rounded to that alignment. Native code can exchange a pointer to that storage with C. Native unions carry no active-member tag.

C bit-field bindings use a storage word and explicit bit ranges. `ReadBits` and `WriteBits` operate on `UInt32` with bit zero at the least-significant end. Confirm the offsets, field widths, and allocation unit with the C compiler for the selected target.

Ordinary classes use naturally aligned fields followed by a 64-bit object identity. Each construction obtains an identity from an atomic counter. Base views preserve that identity.

Inherited fields keep their declaration order and byte offsets as a prefix. Derived fields immediately follow the inherited fields subject to their own alignment. The identity is located after both sets of fields, so a base view is formed by projecting fields and identity to the base representation.

Virtual families use a compiler-generated dispatch function and a tagged snapshot of projected derived storage. This lets virtual calls on a copied base view select the concrete implementation and lets updates to the base fields reach the selected method.

An interface argument carries a context pointer and a pointer to its method table. A typed adapter recovers the concrete receiver and dispatches each call, including virtual methods.

Plain classes carry only identity metadata. The compiler attaches virtual state to a virtual family. Structs and records have neither hidden identity nor virtual fields and can use the same field layout as their C equivalents.

A move-only class stores owned allocations through their handles. Object storage includes the handles and identity. The ownership verifier controls which binding can invoke cleanup, and the memory report separately counts allocation bytes.

For manually managed native storage, use a native-compatible struct as the payload and keep its lifetime with the storage owner. Typed unsafe loads and stores use the same representation as ordinary struct values. The caller supplies sufficient live storage.

The runtime type tag is present only on virtual receiver families. Statically decidable type tests need no metadata or runtime lookup.

Keep an LLVM layout probe for each published binary storage type across compatible package releases. Use `target-layout --Target Target --Input Current.ll --VerifyAgainst Published.ll` to check named types on each supported target. Published probes must retain their name, allocation size, alignment, field order and offsets, and nested storage representations. A release can add probes. Keep public function signatures under their separate calling convention contract.

`SizeOf`, `AlignOf` and `OffsetOf` return `USize` byte counts. They are compile-time expressions for types with fixed layouts. Virtual family storage is finalized across the compilation, so it requires a runtime query. `OffsetOf` checks member visibility and returns the location of the named field.

The target data-layout suite checks default, packed, nested, array and native-union representations against Clang for Windows and Linux on x64 and ARM64.
