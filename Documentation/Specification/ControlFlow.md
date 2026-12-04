# Edition 1 conditional and loop control flow

`If (condition) { ... }` checks one Boolean expression. `Else { ... }` selects the false branch. `Else If` chains evaluate conditions in order until one is true. Conditions require parentheses, and bodies require braces. A value-returning function must return a value on each returning path. A `Void` function uses `Return;`. A function path can also terminate without returning. A statement after unconditional transfer reports `Flow001`.

`While (condition) { ... }` checks its Boolean condition before each iteration. `Break;` leaves the innermost loop. `Continue;` leaves the current iteration, then takes that loop's next condition or step. Both clean up the scopes they leave. The grammar uses unlabeled loop transfers.

Import `Robix.Language` syntax for these additional loops.

| Form | Rule |
| --- | --- |
| `For (index In start ..< end) { ... }` | Evaluate the two `Int32` bounds once, left to right. Iterate upward to the exclusive end. |
| `For (index In start ..= end) { ... }` | Include the end when the range is nonempty. The final maximum integer requires no increment. |
| `Repeat (count) { ... }` | Evaluate the `Int32` count once. Counts at or below zero produce no iterations. |
| `Loop { ... }` | Repeat the body indefinitely until a transfer leaves the loop. |
| `Do { ... } While (condition);` | Execute the body before the first condition check. |

The range variable is immutable and local to the body. A reversed range is empty. Edition 1 uses ranges and repeat counts as its counted-loop forms. The bootstrap lowers package forms to the same checked control-flow and cleanup machinery as `While`. Nested loops keep their own transfer targets. A `Break` or `Continue` outside a loop reports `Flow002`.
