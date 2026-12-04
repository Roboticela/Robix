# Edition 1 interactive input

The interpreter accepts declarations, scalar session bindings and assignments, and bare expressions or `:Eval` expressions. A complete expression may end with one semicolon. The interactive result displays an `Int32` or `Bool` value when evaluation produces one. The `:Type` and `:Inspect` commands provide the verified type and available scalar representation.

The primary prompt is `>`, and the continuation prompt is `.`. The lexer ignores delimiter characters inside comments and strings. An unclosed brace, bracket, parenthesis, string, or block comment requests more input. The session discards unfinished input on `:Cancel`. `:Reset` also clears stored imports, declarations, and scalar bindings, and `:Quit` ends the session.

`:Define` accepts a declaration, while `:Eval`, `:Type`, and `:Inspect` accept expressions. `:Memory` reports retained scalar bindings and compiler memory information. The interpreter verifies a proposed declaration before recording it. Failed declarations leave the previous session unchanged. Session persistence covers source declarations and scalar values. Resources created while an expression runs are owned by that invocation and are released by its normal cleanup path.
