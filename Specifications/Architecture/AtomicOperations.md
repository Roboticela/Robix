# Atomic operations and memory ordering

Robix atomics operate on naturally aligned 8-, 16-, 32-, and 64-bit integers in address space 0 on the registered x64 and ARM64 targets. `AtomicIsLockFree(Type)` and the target layout report expose this width contract. Unsupported types fail verification. Code needing a wider or differently represented atomic value must use explicit synchronization.

`AtomicLoad` reads, `AtomicStore` writes, and `AtomicExchange` replaces and returns the old value. `AtomicAdd`, `AtomicSubtract`, `AtomicAnd`, `AtomicOr`, and `AtomicXor` return the old value. Integer updates wrap to the width of the pointee. `AtomicCompareExchange` performs a strong comparison and returns whether it replaced the expected value.

`Relaxed` requires atomicity without cross-location ordering. `Acquire` orders later accesses after the atomic read. `Release` orders earlier accesses before the atomic write. A matching acquire that reads a release synchronizes those accesses. `AcquireRelease` combines those properties for an update or fence. `SequentiallyConsistent` adds a single order for sequentially consistent operations and is the default.

Loads accept Relaxed, Acquire, or SequentiallyConsistent. Stores accept Relaxed, Release, or SequentiallyConsistent. Compare-exchange takes both success and failure orders when either is supplied. The failure order accepts Relaxed, Acquire, or SequentiallyConsistent subject to the success order. `MemoryBarrier` accepts Acquire, Release, AcquireRelease, or SequentiallyConsistent.

LLVM lowering uses atomic loads and stores, atomic read-modify-write instructions, compare-exchange, and fences. Relaxed maps to LLVM monotonic ordering. Volatile accesses order device or externally observable operations according to their device contract. Shared ordinary memory still needs synchronization for conflicting accesses.

The frontend records atomic effects separately from unsynchronized native reads and writes. Native code executes atomics under explicit hardware permission and an unsafe boundary. The interpreter verifies the source but requires native execution for hardware operations.
