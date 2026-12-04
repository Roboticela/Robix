# Edition 1 recoverable and fatal errors

`Robix.Core.Error` is an interface with `Code(): Int32` and `Message(): String`. Packages implement the interface on their error values to expose a machine-readable code and a human-readable description. Callers can use the interface without depending on a particular error representation. Error codes are interpreted within the providing package's contract.

`Robix.Core.Exception` extends `Error` as the base interface for user-defined exception values. It preserves the inherited code and message methods and supports a standard projection to `Error` for reporting.

A concrete class implementing `Robix.Core.Exception` can be declared in `Throws`, constructed for `Throw`, and handled by a `Catch` of its concrete type. The class must be copyable. Throwing carries its value and identity through the typed error path.

`Robix.Core.Option<T>` represents presence with a `Bool` and a copyable payload. The `Recoverable` package provides an `Option` with a presence accessor and `Result<T, E>` with a success tag, value field, and error field. Inspect the tag first. Reading an inactive field through `Value()` or `Error()` triggers `Panic`. These contracts use ordinary package types.

`Recoverable.ResultVoid<E>` carries a success tag and an error field without a success payload. `Succeeded` tests its tag. `Error()` returns the error on failure and panics on success. The construction arguments are the tag and an error value, which remains inactive on success. There is no `Value()` member.

`PropagateFailure(result);` evaluates a `Recoverable.Result` or `Recoverable.ResultVoid` once. If it failed, the current callable returns that value after its ordinary cleanup. On success, execution continues. The nominal result type must match the callable's declared return type.

`expression?` propagates a failed payload-bearing `Result` from an ordinary function with the same result type. On success it evaluates to the result's payload. Use `PropagateFailure` for `ResultVoid`. Both forms run normal return cleanup on the failure path.

A single `?` after a type belongs to the nullable annotation. A single `?` after a value expression belongs to result propagation. `?.` and `??` remain whole tokens for safe access and coalescing. Parenthesize a completed cast before propagating it, as in `(value As ResultType)?`.

Applying postfix `?` to a nullable value reports `Result002` at the question mark and points to the nullable-access operators.

Both tools warn with `Result003` when a direct call returning a `Recoverable` result is used as a statement and its result is discarded. Assign the call to a binding to inspect the result, or propagate failure from a compatible callable.

`Throws E` declares the concrete payload type for a function's throwing path. An error payload is a user-defined enum or struct. `Throw value;` passes the value to the nearest matching typed `Catch`, then to the declared throwing result when the callee has no matching handler. A `Try` has one `Catch (error: E)`, and matching uses the nominal payload type. A throwing call requires a matching handler or a compatible throwing signature.

`Rethrow;` propagates the payload of the enclosing `Catch` without reconstructing it. The current handler has already been removed from consideration. A rethrow can reach an outer matching handler or the function's declared throwing result. The verifier rejects `Rethrow;` outside a handler. In the kernel profile, import the exception forms used by the source from `Robix.Language.Exceptions`.

Typed exception delivery releases resources in scopes exited on the way to the handler or caller. An unhandled explicit `Throw` and `Panic;` produce fatal termination through the runtime, with diagnostics where available. `Never` designates a named function whose execution has no returning path. Hosted exception handling is unavailable in the freestanding profile. Fatal paths use the applicable target's termination mechanism.

`Try { ... } Finally { ... }` and `Try { ... } Catch (...) { ... } Finally { ... }` run the final block once when the protected statement exits. A matching catch runs before the final block. Return, loop exits, typed exception propagation, and runtime unwind run the same registered cleanup. The final block captures referenced copyable outer values at `Try` entry. It cannot return from the enclosing function or transfer control to its loop.
