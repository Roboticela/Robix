# Edition 1 nullable types

Types are non-nullable unless their annotations end in `?`. A nullable type can represent `Null` or a value of its element type. A type annotation, parameter, field initializer, assignment, or result type determines which nullable type a `Null` literal belongs to. The standalone literal has type `Ptr?`. Uninitialized bindings are rejected, including nullable ones.

Nullable pointers and typed text references use the null address for absence. Nullable scalars and copyable aggregates use a presence tag and a payload. `Some(value)` adds presence explicitly. `value As T` and `Require(value)` check presence before extracting it. A literal `Null` cannot be converted to a non-null type.

`value?.Member` evaluates the receiver once and evaluates the member access only when the receiver is present. `value ?? fallback` evaluates the fallback only when the value is absent. The fallback can supply the element type or another nullable value. `binding ??= value;` updates a nullable mutable local only if it is absent. These forms preserve the effects of the skipped expressions, including skipped calls.

`value != Null` and `value Is ElementType` narrow a stable immutable binding in the true branch. Mutable bindings need a checked projection or safe selection. A direct access through an unverified nullable receiver reports `Null001`. Nullable function parameters, return values, and fields retain their declared representation across the boundary.

`Robix.Core.Option<T>` is an ordinary generic struct with an explicit presence flag and value field. The compiler does not convert it implicitly to or from `T?`. Nullable types accept copyable payloads. Destructible owners use the ownership model, where a live registered owner receives cleanup, and cannot be embedded in a copyable nullable value.
