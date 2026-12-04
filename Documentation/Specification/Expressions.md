# Edition 1 expressions and evaluation order

Literals and identifiers produce typed values. Parentheses group an expression. Unary `+` and `-` accept numbers. Unary `!` accepts `Bool`, and unary `~` complements an integer's bits. Binary expressions check their operands against the operation's permitted types. A surrounding type annotation, return type, or parameter type supplies context for numeric literals.

Calls, member selection, and array indexing bind to the preceding value. A named type can be called to construct a value. `Array` indices use `Int32` and start at zero. The compiler rejects a constant out-of-range index. A dynamic index is checked before any element is accessed. `IsType(value, Type)` tests a value or dynamic binding against a type. `AsType(value, Type)` performs a checked type projection.

`[first, second]` constructs a fixed array by value through `Robix.Language.Collections.CollectionLiteral`. With a declared array type, its shape and element type guide each initializer. Otherwise, the number of expressions supplies the length and the first expression supplies the element type. The initializers must fill every element and agree with its type. Empty literals are invalid for fixed arrays. Nested literals form rectangular arrays. Assignments such as `grid[row][column] += value;` evaluate and check indices in order and require a mutable, unborrowed array binding. Fixed array construction and indexing use value storage without heap allocation.

`List[first, second]` constructs a sized list value and uses the same syntax activation as array literals. Its type is `List<T, N>`, with `T` the common element type and `N` the length. Lists and arrays share ordered indexing and value storage, and require matching collection types at typed boundaries.

`Map { key: value, otherKey: otherValue }` constructs a fixed value map through the collection literal syntax profile. Entry expressions evaluate from left to right, with each key before its value. The keys agree on one integer, Boolean, character, or enum type, and values agree on one scalar type. Repeated literal keys receive `Collection002`. Equal dynamic keys trap. `MapGet(map, key)` returns the associated value or traps if the key is absent. This form supports up to 64 entries.

`Set { first, second }` constructs a value set of up to 64 unique integer, Boolean, character, or enum elements of a single type. `SetContains(set, value)` tests membership. Literal duplicates receive `Collection002` and dynamic duplicates trap. Set equality and hashing ignore the order of the initializers.

An empty `List[]`, `Map {}`, or `Set {}` requires a contextual type with zero length, for example `List<Int32, 0>`, `Map<Int32, Bool, 0>`, or `Set<Int32, 0>`. The context supplies the element and key types. Empty literals without a context are rejected.

An iterable fixed array or list yields elements in increasing index order. `Var iterator = Iterate(values);` creates a local cursor over a value snapshot. `IteratorLength(iterator)` returns the snapshot length as `Int32`. Iterator state is local to its scope. The snapshot uses stack storage and does not hold a lease on the source.

An iterator starts before the first entry. `IteratorNext(iterator)` advances to the first or subsequent entry and returns `True` when it can be read. Once exhausted it remains exhausted and advancement returns `False`. `IteratorCurrent(iterator)` reads the current element without advancing and traps before the first successful advance or after exhaustion.

`Iterate` owns its value snapshot. `BorrowIterate(local)` creates a shared iterator over a local array or list. `MutIterate(local)` creates an exclusive iterator over a mutable array or list. `IteratorWrite(iterator, value);` replaces a current element through an exclusive cursor and leaves the cursor position unchanged. A borrow lasts for the scope of its iterator and uses the ordinary read and write conflict rules.

A shared iterator prevents replacement of its source or any source element. An exclusive iterator additionally prevents direct reads through the original binding. `EndIteration(iterator);` ends a local cursor early in its declaring scope and releases the source borrow. Cursor exhaustion alone does not release the borrow. `IteratorWrite` computes and checks the destination before it evaluates the new value.

`List[For (item In values) => expression]` maps a fixed array or list into a list of the same length. It evaluates the source once and evaluates the expression once per element in index order. The iteration binding is immutable and local to the mapping expression. A declared list type supplies the expected element type. The kernel profile activates this form with `Import Syntax Robix.Language.Collections.{Comprehension};`.

`MapIterate(values, mapper)` stores a snapshot of an `Int32` sequence and a `Function(Int32): Int32`. A successful advance invokes the mapper once. Repeated current-value reads reuse the cached result. Ending the cursor leaves unvisited elements unprocessed. Construction and unsuccessful advances do not call the mapper.

`Iterator Function Pair(value: Int32): Int32 { Yield value; Yield value + 1; }` declares a generator with a fixed sequence of `Yield` expressions. Its parameters and yield type are concrete scalars or enums. The body contains one to 256 direct yields, each checked against the declared type. Kernel-profile files import `Robix.Language.Iteration.{Iterator}` to activate the declaration and its `Yield` grammar.

`Var values = Generate(Pair(20));` evaluates the arguments once and stores them by value with a local cursor. Each successful `IteratorNext` evaluates just the next yield and caches its value. Multiple cursors over the same generator advance independently. Generator arguments, current values, and cursor state live no longer than the cursor's declaring scope.

A generator can put `Finally { ... }` after its last yield to register cleanup. Each cursor captures its arguments for that block. `EndIteration` or scope cleanup runs it exactly once, whether the cursor reached the end, stopped early, or was never advanced. The block executes with a `Void` result and can read the captured arguments.

`Function (value: Int32): Int32 { Return value; }` creates a block-bodied anonymous callable. `Function (value) => value + 1` is the expression-bodied form. The omitted types default to `Int32`. These forms can reference their parameter, visible declarations, and one explicit scalar capture. A conditional is written as an `If` statement.

Operands, receivers, indices, and arguments are evaluated in written order. The callee and method receiver are evaluated before their arguments. The left operand of `&&` or `||` must be `Bool` and controls whether the right operand is evaluated. The constant-expression subset uses eager Boolean `&` and `|`.

Assignment is a statement. A `Mut Var` target is resolved before evaluating the assigned value. Compound assignment loads the old value once, evaluates the right side, applies the corresponding arithmetic or bitwise operation, and stores the result. A borrow may prevent assignment. Ordinary expressions whose results carry ownership must establish a local owner before subsequent use. A direct `Void` call can stand alone. Value-producing expressions must be used, and cleanup follows the established owner and scope.
