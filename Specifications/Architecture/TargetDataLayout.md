# Target data layout

Use `target-layout --Target <name>` to inspect pointer, primitive, and native integer storage. The report separates LLVM storage capabilities from types admitted by Edition 1. Use `--Input <module.ll>` to query each LLVM global's type in declaration order. The report includes ABI alignment and allocation size, struct offsets, array stride, and target endianness. The native backend rejects explicit triples or data layouts that conflict with the selected machine.

Robix aggregates use LLVM field alignment and allocation size, including internal and trailing padding. Array stride is the allocation size of an element. Packed layouts use byte alignment. Empty structs have zero allocation size. Explicit storage alignment must be a power of two up to 4096 bytes. Raw unaligned access requires the unsafe boundary. Atomic accesses require their natural alignment.

The compiler's `SizeOf`, `AlignOf`, and `OffsetOf` lower through LLVM, and `Robix.Memory.Managed.Layout` exposes pointer size and alignment. The bootstrap frontend uses the selected native target's registered pointer width for native integers and packed pointer fields.
