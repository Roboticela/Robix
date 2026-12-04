# Edition 1 numeric literals

Decimal integers use ASCII digits. Prefixes `0x`, `0b`, and `0o` select hexadecimal, binary, and octal. The prefix letter and hexadecimal letters may use either case. A single `_` may separate two digits in the same digit run. It cannot touch a prefix, decimal point, exponent marker, sign, another separator, or the end of a run. Leading zeroes in an unprefixed integer preserve decimal interpretation. `008` means eight.

```ebnf
decimal-integer = decimal-digits ;
integer-literal = decimal-integer | hexadecimal-integer | binary-integer | octal-integer ;
floating-literal = decimal-digits , "." , decimal-digits , [ exponent ] | decimal-digits , exponent ;
exponent = ( "e" | "E" ) , [ "+" | "-" ] , decimal-digits ;
```

A digit run begins and ends with a digit and uses the selected radix. `4.` is an integer and a dot. `.5` is a dot and an integer. Hexadecimal floating-point notation is unsupported. The lexer reports malformed runs as `Syntax003`. A leading minus is a separate operator applied to a literal, and the exponent sign forms part of its token. The grammar has no leading unary plus for numeric literals.

An uncontextualized integer literal has type `Int32`. A typed initializer, argument, assignment, or return can provide an integer destination type, including its signedness and width. `Int64(42)` and `UInt8(0xFF)` supply that type explicitly. Bare integers and floating literals occupy distinct categories. A floating context selects `Float32` or `Float64` for a floating token, and the default is `Float64`. `Float32(12)` explicitly constructs a float from a decimal integer spelling. Comparisons and inferred initializers with no numeric destination use the defaults. Literals receive the destination type before range checking, so the signed minimum is valid with unary `-`. Unsigned literals reject unary `-`.

`Numeric001` reports an integer literal outside its type's range. Integer literal operands are canonicalized before evaluation. Checked `+`, `-`, and `*` fold compile-time integer operands of the same type, with overflow rejected before code generation. `Const` accepts supported scalar constant expressions, including typed integers and individual floating constants. Floating arithmetic currently requires emitted operations.

Floating conversion rounds directly to the selected type. Representable subnormal values and signed zero are allowed. Finite literals that overflow receive `Numeric002`, and a nonzero literal that rounds to zero receives `Numeric003`. `Float32(Infinity)`, `Float64(-Infinity)`, `Float32(NaN)`, and `Float64(NaN)` explicitly select special values. `NaN` generates a quiet NaN. `Infinity` and `NaN` remain identifiers outside these constructors.

The shared compiler and interpreter implement the full literal model described here. The narrow self-hosting translator retains its decimal `Int32` subset. The [numeric workflow](../../Tests/NumericWorkflow.py) exercises lexer tokens, native and interpreted execution, and range failures.
