# Edition 1 interactive input

The interpreter accepts declarations, scalar session bindings and assignments, and bare expressions or `:Eval` expressions. A complete expression may end with one semicolon. The interactive result displays an `Int32` or `Bool` value when evaluation produces one. The `:Type` and `:Inspect` commands provide the verified type and available scalar representation.

A `Void` call submitted with `:Eval` or as an expression runs once and produces no result event. `:Type` reports `Void` without executing the call.

The primary prompt is `>`, and the continuation prompt is `.`. The lexer ignores delimiter characters inside comments and strings. An unclosed brace, bracket, parenthesis, string, or block comment requests more input. The session discards unfinished input on `:Cancel`. `:Reset` also clears stored imports, declarations, and scalar bindings. Use `:Help` to list the session commands and `:Exit` or `:Quit` to leave.

The REPL learns imported statement and expression forms from the compiler after it verifies an import. A block form keeps the continuation prompt until a body arrives. A grammar expansion name on its own also requests more input. Completed statement forms execute without a result value.

`:Define` accepts a declaration, while `:Eval`, `:Type`, and `:Inspect` accept expressions. `:Memory` reports retained bindings and compiler memory information. The interpreter verifies a proposed declaration before recording it. Failed declarations leave the previous session unchanged.

`Var cell = Own(value);` retains a session-owned `Int32` cell. `ReadCell(cell)` reads its value and a top-level `WriteCell(cell, value);` updates it after verifying and evaluating the expression. Evaluations receive their own scoped copies of session cell values. Native pointers and loans into those copies expire at the end of evaluation. Resources created within an evaluation follow the evaluation's normal cleanup path.

`:Drop name` releases one session-owned cell and makes the binding name available again. `:Reset` releases all session-owned cells before clearing the rest of the session. Quitting or closing input releases any remaining cells automatically.

Interactive code uses the virtual source name `<interactive>` in compiler diagnostics and runtime traces. Diagnostics from imported files retain their own source locations.
