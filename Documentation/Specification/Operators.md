# Edition 1 operator precedence

This table lists the operators from tightest to loosest binding. Parentheses override the table. Operators evaluate their operands in written order.

| Operators or form | Association |
| --- | --- |
| Call, construction, indexing, member selection | Left to right |
| Prefix `+`, `-`, `!`, `~` | Right to left |
| `Is`, `As` with a type operand | Left to right |
| `*`, `/`, `%` | Left to right |
| `+`, `-` | Left to right |
| `<<`, `>>`, imported infix operators | Left to right |
| `<`, `<=`, `>`, `>=` | Non-associative |
| `==`, `!=` | Non-associative |
| `&` | Left to right |
| `^` | Left to right |
| `\|` | Left to right |
| `&&` | Left to right |
| `\|\|` | Left to right |
| `??` | Right to left |
| `=` and compound assignment | Statement-only |

`x < y < z` and `x < y == True` require separate comparisons or explicit parentheses. Compare values separately with `&&` when both constraints must hold. Conditional branching uses `If` statements. The grammar has no increment or decrement postfix operators.

Adjacent angle tokens form a shift in an expression. A generic argument list consumes its closing tokens individually. This allows nested types ending in `>>`. Parenthesize a shift inside a constant generic argument when its right edge could be read as a closing angle. A package registers its infix name at the fixed shift tier. This preserves a stable precedence table and lets the compiler reject duplicate or conflicting spellings during imports.
