# Native allocator

The native allocator descriptor specifies an ABI version, its byte size, a context, and allocation and release callbacks. Allocation accepts a byte count and a positive power-of-two alignment. It returns an explicit status for invalid requests, arithmetic overflow, provider failure, budget exhaustion, and allocator mismatch.

An allocation handle records the original allocator, address, byte count, and alignment. Move transfers that handle. Release consumes it and routes the storage back to the same allocator instance. Allocator descriptors and their contexts must outlive their allocations. A resize preserves the first bytes common to the old and new blocks. Failure preserves the original allocation and its contents.

The hosted runtime supplies a system-backed allocator. Freestanding callers can supply their own allocator or omit allocation entirely. Managed language destructors run through the existing lexical cleanup mechanism. Native allocation handles can coexist with manual allocations, and each allocation retains the release contract of its provider.

Reference counting is optional for native handles and requires synchronization by the caller when shared across threads. Neither the allocator ABI nor managed cleanup requires a tracing collector.

A provider can attach a live-byte budget and event callback. The budget charges each live allocation, including both blocks during resize. Acquisition and release events identify the affected address, size, and alignment. Callbacks must avoid reentering the same allocator. These measurements count requested storage bytes.

Invalid allocation operations return status codes. Robix operations that require storage retain their runtime safety diagnostics when their allocator fails. A zero-size allocation succeeds with an empty handle, and resizing to zero releases the current block. Allocation checks overflow before invoking the provider.
