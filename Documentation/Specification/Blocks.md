# Edition 1 blocks and statements

A statement can declare a local, perform an assignment, call a `Void` function, transfer control, or form a block. A block uses braces and may appear as an independent statement. A lone semicolon is an empty statement. Statement forms with a terminator require it in source files. A brace closes its block without a trailing semicolon. An empty block is valid.

A block opens a lexical scope. Locals declared in the block are visible after their declarations and until the closing brace. An active local binding cannot be shadowed. The block can read visible outer bindings and update writable ones if borrow checks permit it. Names declared in sibling blocks have independent lifetimes. A borrow introduced in the block ends with that block.

An initialized owner is registered only after its initializer succeeds. The scope cleans up its owners in reverse acquisition order. A regular scope exit cleans up the scopes it leaves, and a return cleans up the whole function. Checked exception and panic handling use the same cleanup records. Explicitly managed allocations must satisfy their release contract on each returning path. A destructible temporary must acquire an owner through an allowed binding or transfer operation.

`Flow001` reports a statement after an unconditional transfer. Syntax diagnostics identify missing delimiters or terminators at the next observed token. Semicolons and closing braces delimit recovery positions. The verified frontend stops code generation on a malformed statement, and an interactive submission can recover at its next complete statement without changing the previous session state.
