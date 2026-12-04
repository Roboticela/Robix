# Edition 1 expressions and evaluation order

Literals and identifiers produce typed values. Parentheses group an expression. Unary `+` and `-` accept numbers. Unary `!` accepts `Bool`, and unary `~` complements an integer's bits. Binary expressions check their operands against the operation's permitted types. A surrounding type annotation, return type, or parameter type supplies context for numeric literals.

Calls, member selection, and array indexing bind to the preceding value. A named type can be called to construct a value. `Array` indices use `Int32` and start at zero. The compiler rejects a constant out-of-range index. A dynamic index is checked before any element is accessed. `IsType(value, Type)` tests a value or dynamic binding against a type. `AsType(value, Type)` performs a checked type projection.

`Function (value: Int32): Int32 { Return value; }` creates a block-bodied anonymous callable. `Function (value) => value + 1` is the expression-bodied form. The omitted types default to `Int32`. These forms can reference their parameter, visible declarations, and one explicit scalar capture. A conditional is written as an `If` statement.

Operands, receivers, indices, and arguments are evaluated in written order. The callee and method receiver are evaluated before their arguments. The left operand of `&&` or `||` must be `Bool` and controls whether the right operand is evaluated. The constant-expression subset uses eager Boolean `&` and `|`.

Assignment is a statement. A `Mut Var` target is resolved before evaluating the assigned value. Compound assignment loads the old value once, evaluates the right side, applies the corresponding arithmetic or bitwise operation, and stores the result. A borrow may prevent assignment. Ordinary expressions whose results carry ownership must establish a local owner before subsequent use. A direct `Void` call can stand alone. Value-producing expressions must be used, and cleanup follows the established owner and scope.
