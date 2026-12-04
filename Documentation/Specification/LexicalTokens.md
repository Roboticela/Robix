# Edition 1 lexical tokens

The [lexical grammar](LexicalGrammar.ebnf) defines productions for the token categories. The [shared source lexer](../../Bootstrap/Include/Internal/Lexer.h) implements them for the Edition 1 compiler frontend used by compilation, interpretation, and verification. The narrower self-hosting bootstrap retains its subset lexer. Use `python -B Bootstrap/Build.py tokens Example.rx` to inspect the shared lexer output as JSON lines.

| Token | Recognition and example |
| --- | --- |
| `Identifier` | An ASCII letter or underscore followed by ASCII letters, digits, or underscores. Examples include `Read` and `_slot2`. |
| `ReservedKeyword` | An exact case-sensitive match in the Edition 1 reserved vocabulary. `Function` is reserved, while `function` is an identifier in the raw report. The compiler's existing naming pass can diagnose and normalize miscapitalized keywords where their syntax is evident. |
| Contextual keyword | The lexer emits `Identifier`. The parser recognizes the spelling only in its owning production, such as `Version` in an import. Package-defined aliases use the same identifier token and are resolved through the selected package's syntax registry. |
| `IntegerLiteral`, `FloatingPointLiteral` | One or more ASCII digits. A decimal point followed by at least one digit makes a floating-point token. Signs are operators. `4.` yields an integer and a dot, while `.5` yields a dot and an integer. |
| `StringLiteral`, `CharacterLiteral` | Double quotes delimit strings. Single quotes enclose one Unicode scalar after escape decoding. The [literal specification](StringLiterals.md) defines raw, multiline, and escaped forms. |
| `Operator` | A shared category for operator spelling. The lexer joins `==` and `!=` and otherwise emits one token per operator character. Operator validity in an expression belongs to the parser. |
| Parentheses, brackets, and braces | Distinct open and close tokens for `()`, `[]`, and `{}`. |
| `Comma`, `Colon`, `Semicolon`, `Dot`, `AttributeMarker` | One token for each of `, : ; . @`. Bracket attributes use the bracket tokens. Lexical recognition of `@` does not enable an attribute production that uses it. |
| Interpolation tokens | The lexer emits a grouped `InterpolatedStringLiteral` with a byte span covering its text, delimiters, and nested expressions. `StringSegment`, `InterpolationStart`, and `InterpolationEnd` remain reserved for a segmented token stream. |
| `Whitespace`, `LineComment`, `BlockComment` | Trivia keeps original byte spans in token reports. The parser skips it. Line comments stop before the newline. Block comments end at the first `*/`. |
| `Invalid` | The raw spelling and original byte span of an unknown character or a malformed token, with a diagnostic code. |
| `EndOfFile` | One zero-length token at physical EOF, even with no final newline. An optional leading BOM occupies bytes but does not form a token. |

The lexer takes the longest spelling recognized by the current token category. Comments take priority over `/`, and a decimal point joins a number only when a digit follows it. Adjacent operators split at the end of each recognized spelling, so `+-` is `+` followed by `-`, `===` is `==` followed by `=`, and `>>=` is `>`, `>`, `=`. The separate `>` tokens allow nested generic arguments to close without whitespace.

Token inspection continues after an `Invalid` token and returns a failing status. It consumes one unknown scalar, a malformed numeric run, or a malformed quoted run through its closing delimiter or the line end. An unterminated block comment consumes through EOF. Invalid UTF-8 fails earlier, during source validation. The compiler reports the first lexical error and stops parsing. [Lexical conformance tests](../../Tests/LexicalWorkflow.py) exercise these recovery boundaries and byte spans.
