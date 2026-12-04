# Edition 1 conditional and loop control flow

`If (condition) { ... }` checks one Boolean expression. `Else { ... }` selects the false branch. `Else If` chains evaluate conditions in order until one is true. Conditions require parentheses, and bodies require braces. A value-returning function must return a value on each returning path. A `Void` function uses `Return;`. A function path can also terminate without returning. A statement after unconditional transfer reports `Flow001`.

`While (condition) { ... }` checks its Boolean condition before each iteration. `Break;` leaves the innermost loop. `Continue;` leaves the current iteration, then takes that loop's next condition or step. Both clean up the scopes they leave. The grammar uses unlabeled loop transfers.

Import `Robix.Language` syntax for these additional loops.

| Form | Rule |
| --- | --- |
| `For (index In start ..< end) { ... }` | Evaluate the two `Int32` bounds once, left to right. Iterate upward to the exclusive end. |
| `For (index In start ..= end) { ... }` | Include the end when the range is nonempty. The final maximum integer requires no increment. |
| `For (index In start ...) { ... }` | Iterate from `start` through `Int32.Max` unless the body exits early. |
| `Repeat (count) { ... }` | Evaluate the `Int32` count once. Counts at or below zero produce no iterations. |
| `Loop { ... }` | Repeat the body indefinitely until a transfer leaves the loop. |
| `Do { ... } While (condition);` | Execute the body before the first condition check. |

The range variable is immutable and local to the body. A reversed range is empty. Edition 1 uses ranges and repeat counts as its counted-loop forms. The bootstrap lowers package forms to the same checked control-flow and cleanup machinery as `While`. Nested loops keep their own transfer targets. A `Break` or `Continue` outside a loop reports `Flow002`.

## Asynchronous functions

Declare a named hosted function with `Async Function Name(...): T`. The compatibility and standard profiles enable `Async` and `Await`. The kernel profile selects them with `Import Syntax Robix.Language.Async.{Async, Await};`.

`Await(Name(...))` evaluates the arguments and waits for an asynchronous call. An ordinary function can use `Await` to wait for a result. The result type is the declared `T`, which must be cloneable or `Void`. A `Void` task is awaited as a statement. Use a value result to carry recoverable failures. Asynchronous result annotations reject `Never`, owners, and `Throws`.

`Return value;` completes a value-returning task after the function's cleanup has run. An expression body supplies the same value for completion. Every returning path must supply the declared type. A `Void` task completes on `Return;` or when its function body falls through.

A local task binding, such as `Var request: Task<Int32> = Fetch();`, captures the arguments and delays execution until `Await(request)`. The annotation is optional. Each task has a frame for its state, arguments and result. The first resume schedules the task and reports pending. The next resume runs the function body and caches the result. An await drives these transitions and consumes the task once. Nested awaits drive their child tasks in the same thread.

An asynchronous `Owned<Int32>` parameter takes an explicit `Move(owner)`. The frame owns the argument while the task is pending. When the body starts, the parameter takes ownership and joins the normal cleanup stack. If the task exits its scope before it starts, the frame releases its owned arguments in reverse order.

An `Await` requires all active loans and borrowing iterators to have ended. The normal last-use and explicit end rules apply before the boundary. Asynchronous signatures reject shared references, mutable references, and borrowed interface parameters.

`CancelTask(request);` consumes a pending local task and releases its captured resources without entering the function body. Awaiting or cancelling that binding again reports `Async005`. Running tasks execute synchronously on the awaiting thread, so cancellation is available before the body starts. The kernel profile imports `CancelTask` from `Robix.Language.Async`.

Task frames register with lexical cleanup when they are created. Scope exit destroys remaining frames in reverse registration order, including on early return, loop transfers, typed errors, and supported fatal unwind. A completed await removes its frame from cleanup before publishing the result. A conditional expression cannot consume a named task because its branches can leave different ownership obligations.

`TaskScope { ... }` groups child tasks in a lexical scope. Awaited children finish before their parent continues. Pending children are cancelled when their scope exits, including when the parent returns. Child task handles stay in the declaring scope and cannot be returned to the caller or transferred into a nested scope. Kernel-profile code imports `TaskScope` from `Robix.Language.Async`.

The generic constraint `Transferable` accepts scalars, enums, and structural value containers whose contents also satisfy the constraint. A standard owned cell is transferable through an explicit ownership move. `ThreadSafe` additionally requires immutable fields and excludes owners meant for single-owner transfer. It implies `Transferable`. Raw addresses, borrowed interfaces and references, and identity-bearing classes lack either guarantee.

Task parameters require transferable types. Passing a mutable value container copies the data into the task frame. Later assignment to the original value cannot change that copy. A managed cell crosses the boundary by transferring its sole owner, so the caller loses access when it creates the task.

Conflicting native accesses to one location require synchronization when they can run concurrently and at least one writes. Volatile reads and writes have observable access semantics and supply no synchronization. Verification rejects asynchronous functions that reach unsynchronized raw native accesses or callbacks through a direct call chain. Atomic access follows its declared memory order. A native callback marked `ForeignContract … = ThreadSafe;` carries the provider's synchronization guarantee.

Only one task or executing function can own a transferred cell at a time. A parent may keep one resource while awaiting a child that owns a different resource. Passing the same owner to several task parameters is rejected before the task takes custody.

`Var gate = Mutex();` creates a scope-local mutex. `Lock (gate) { ... }` acquires it for the enclosed block and releases it on exit. Acquisition uses atomic acquire ordering and release uses atomic release ordering. Contention traps in the single-threaded scheduler. A mutex stays in its declaring function. The kernel profile imports `Mutex` and `Lock` from `Robix.Language.Async`.

The lock guard releases the mutex on fallthrough, `Return`, `Break`, `Continue`, typed error propagation and supported fatal unwind. `Lock002` rejects re-entering the same mutex or awaiting within its guarded block.

Concurrency verification propagates suspension effects through direct calls and registered cleanup actions. A call from a lock body reports `Lock003` if its call chain can await or reaches an indirect target whose suspension behavior cannot be established.

`Var pipe = Channel(capacity);` reserves a FIFO for `Int32` values. Its constant capacity must be between 1 and 4096. `ChannelSend(pipe, value)` returns `False` when the channel is full and keeps all previously queued values intact. `ChannelReceive(pipe)` returns the oldest queued value as `Int32?`, or `Null` on an empty channel. These operations return backpressure to the caller without blocking. A parameter of type `Channel<Int32>` accepts the channel for a synchronous call or a scoped child task. The channel stays owned by its original lexical scope, and the scheduler executes channel operations on one thread.

The structured scheduler rejects `DetachTask(task)` with `Async011`. Every task is attached to a declaring scope that can await, cancel, or destroy it. Detachment is unavailable even when all arguments are transferable.

The compiler and interpreter report `Async009` for unsynchronized native access or an indirect call whose concurrency behavior they cannot verify. They report `Async012` once per task binding when a reachable path can exit the scope without awaiting or cancelling it. Implicit cleanup still cancels the pending task on that path.

## Function contracts

A `Requires (predicate)` clause follows a function's signature and is evaluated after arguments bind, before the function body runs. The predicate must return `Bool` and uses the read-only expression subset. If it evaluates to false, `RequiresFailed` is reported and runtime cleanup runs before termination. Kernel-profile code imports `Requires` from `Robix.Language.Contracts`.

`Ensures (predicate)` follows the signature and any `Requires` clause. It runs before each normal return, including an expression body's return. `Result` names the returned value when the function returns a value, and parameters refer to their original values at entry. A false predicate reports `EnsuresFailed` and unwinds active cleanup. Kernel-profile code imports `Ensures` from `Robix.Language.Contracts`.

A class or struct declares `Invariant (predicate);` after its fields and before its methods. The read-only predicate can refer to ordinary fields by name. The compiler checks base invariants first, then the concrete invariant, after construction and after field or property updates. A field of an invariant-bearing value cannot be mutably borrowed because that would bypass the check. If a predicate fails, `InvariantFailed` triggers cleanup. Kernel-profile code imports `Invariant` from `Robix.Language.Contracts`.
