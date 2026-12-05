# Native pointer representation

The registered x64 and ARM64 targets use 64-bit addresses. LLVM confirms the pointer size, alignment, and endianness for each target. `ISize` and `USize` have the native address width.

Address space 0 supplies ordinary native pointers. Address space 1 is an explicit hardware address space and requires hardware permission to access. The current targets report 64-bit storage and eight-byte alignment in both spaces.

`Ptr<T>` preserves its pointee and address space in the verifier. `Ptr` carries an opaque address. Nullable pointers use all-zero bits for `Null`. Typed storage and pointer values have distinct alignment requirements.

`Offset(pointer, distance)` lowers to a byte-addressed LLVM GEP with an `ISize` displacement. It preserves pointer type and address space. `AddressOf` extracts native address bits as `USize`. `AddressFrom` accepts nonzero native address bits under hardware permission and produces a pointer in space 0.

Tracked pointers from `Address` or `BufferAddress` retain their storage owner and byte extent through direct aliases, offsets, retyping, and nullable wrappers. Known out-of-bounds offsets and accesses fail verification. A runtime check enforces dynamic offsets on tracked storage. A pointer can designate the end of the allocation for address computations and comparisons. Dereferencing it requires bytes within the allocation.

Pointer values support equality for compatible pointer types and nullability. Opaque pointers support `SameAddress`. Pointer order and arithmetic operators are unavailable. An explicit `PointerTo` with the hardware address space creates an LLVM address-space cast. Ordinary conversions preserve address space.

`DeviceLoad` and `DeviceStore` operate on volatile Int32 storage in address space 0 under hardware permission. An integer-to-pointer conversion supplies an address in the program's addressing environment. A physical or bus address requires a platform mapping to become a usable program address.

`PinnedBuffer` owns a hosted runtime lock and retains its virtual address until cleanup. A DMA contract passes that virtual address, the byte length, and the declared direction to a trusted native provider. The provider owns device mapping and must complete or cancel device access before returning.

`LoadAligned` and `StoreAligned` check the natural alignment of the pointee and emit accesses at that alignment. `LoadUnaligned` and `StoreUnaligned` use byte alignment, as do `Load` and `Store`. All raw access operations require an explicit `Unsafe` boundary.

The verifier carries tracked raw pointer origins in typed values up to lowering. External pointers and values reconstructed from integer addresses require a caller-supplied lifetime and extent contract.
