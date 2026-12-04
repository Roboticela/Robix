# Edition 1 bindings and initialization

`Var value: Int32 = 42;` declares a local with an explicit type. `Var value = 42;` infers its type from the initializer. A local requires exactly one initializer and becomes visible when its declaration finishes. Local bindings have no implicit initial value. Declare each local separately. An inner block may introduce a name after the outer binding is out of scope. A name already visible as a local or active ownership binding cannot be shadowed.

`Var` is immutable. `Mut Var` creates a writable binding with the same initialization rules. Assignment is a statement with a terminating semicolon. It evaluates the right side with the existing binding's type and stores the result after type and borrow checks succeed. Binding mutability governs reassignment. Mutation of the bound object or storage follows its field, method, property, or reference contract.

Constructor fields are initialized by the complete `Return Fields(...);` initializer, in layout order, before the constructed value becomes available. An implicit constructor uses the same explicit field arguments. The compiler requires every ordinary and immutable field value and checks its declared type.

`Const NAME = expression;` declares a compile-time scalar. An optional type annotation supplies numeric context and is checked against the resulting type. Initializers can use scalar literals, previous constants, scalar operators, and previous `Const Function` declarations. A `Const Function` has concrete scalar parameters and one scalar `Return` expression. It can use its parameters, earlier constants and constant functions, and scalar operations. Compile-time evaluation has a nesting limit. The same definition is callable at runtime with dynamic arguments.

Edition 1's binding grammar has no tuple destructuring. A language package may introduce binding syntax through verified expansion, subject to the kernel's initialization and ownership rules. The current declarative templates expand a single binding. A value-producing expression must be bound, returned, or passed to a consumer. A `Void` call may stand alone. `_` is reserved. Discarding a destructible value through an implicit temporary is rejected, and normal cleanup follows the lifetime of its owner.

`Binding001` identifies missing initialization and multiple declarations. `Binding002` rejects reassignment of immutable locals. `Binding003` rejects assignment to constants. `Binding004` identifies invalid constant function declarations and compile-time evaluation failures.
