# Stack frames

The registered x64 and ARM64 targets grow their stacks downward and maintain the platform call alignment of 16 bytes. Windows x64 callers reserve 32 bytes of home space. Linux x64 hosted leaf code can use its red zone. Freestanding and interrupt code cannot rely on one.

The compiler represents fixed storage as LLVM entry-block allocations. LLVM applies the pointee's natural alignment or a stronger explicit alignment and generates matching stack adjustment before calls and returns. Debug emission preserves RBP on x64 or X29 on ARM64. Windows ARM64 retains its frame-chain policy in optimized code.

Hosted stack limits come from the operating system. Large Windows stack frames use the platform stack probe. Freestanding startup owns stack reservation and any guard or probe implementation it needs. The Robix source frontend accepts fixed-capacity stack buffers, so the compiler can charge their allocation and alignment against `StackBudget`.

Borrowed stack values are valid within their live storage scope. Lowering reserves call temporaries and result slots in the caller frame for their required lifetime. Registered cleanup runs before the function returns or propagates a checked failure.

LLVM can perform a tail call when the ABI permits it and there are no remaining frame or cleanup actions after the call. Robix does not require tail-call elimination. Memory analysis charges explicit objects, alignment, and its per-call allowance and accounts for direct callees with known frame estimates.

Freestanding startup may configure its own stack before entering Robix code. Startup supplies writable storage, a correctly aligned stack pointer, and the appropriate entry and termination code for the target.

The x64 interrupt calling convention uses the processor's interrupt frame with an interrupt return. Robix interrupt handlers cannot make calls, trap, or allocate local stack storage. The platform is responsible for installing the handler and configuring its interrupt stack.

The compiler rejects returns of references into local storage. It also rejects a raw pointer return when its tracked origin is a local allocation.
