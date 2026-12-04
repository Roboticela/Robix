# Edition 1 function declarations and calls

`Function Add(first: Int32, second: Int32) -> Int32 { Return first + second; }` defines a named function. A parenthesized list specifies zero or more parameters. Each parameter requires a type. Both `->` and the existing `:` introduce the result type. A concrete value-returning function can use `=> expression;` in place of a block. A `Void` function returns with `Return;`, and a returning path in a value function must return its declared result.

Parameters are immutable local bindings by default. `Mut value: Int32` creates a writable local copy of a scalar parameter. `Ref<T>` and `MutRef<T>` borrow a caller binding for the call. The latter permits writes through the reference. Return and field annotations exclude references. Passing aliases of the same origin is rejected when either argument is exclusive.

`Owned<Int32>` in an ordinary concrete signature consumes an automatically managed standard cell. The caller spells the transfer `Move(owner)`. After argument evaluation succeeds, cleanup responsibility passes to the callee and the original binding becomes unusable. The callee can read, write, or transfer the cell using the ordinary ownership rules.

Value parameters can declare scalar constant defaults at the end of an ordinary signature. `Add(1, second: 2)` and `Add(second: 2, first: 1)` are valid. Positional arguments precede named arguments, and argument expressions evaluate in written order. The callee receives values in declaration order. Defaults apply to omitted arguments. `Call001` identifies invalid argument names, counts, and placement.

A final `...items: Int32` accepts up to 1024 positional values. In that argument list, `...array` expands an `Array<Int32, N>` in element order after evaluating the array once. The body reads the pack's length with `ArgumentCount(items)` and an element with bounds-checked `ArgumentAt(items, index)`. A pack is backed by caller storage for the duration of the call.

Managed functions are public by default. An explicit `Public Function` or `Private Function` declares package visibility. `Overload Function` adds an exact parameter-type signature to an existing name. Matching uses positional argument types. Return-only distinctions are rejected. Defaults are excluded from overload sets, which report `Call003` when no signature matches.

A concrete function can recursively call itself. For mutual recursion, put a `Forward Function` signature before the first body and provide its matching definition in the same compilation. Missing or mismatched definitions report `Call001`. A missing result on a returning path reports `Call002`. Function attributes and declared effects are checked by the corresponding package validators and kernel verification passes.
