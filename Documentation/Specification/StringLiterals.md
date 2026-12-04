# Edition 1 string and character literals

Ordinary strings use `"…"` and characters use `'…'`. Raw single-line strings use `r"…"`. Triple quotes delimit raw multiline strings and normalize CRLF to LF in the value. Raw forms preserve backslashes. The first matching delimiter closes a raw form. Ordinary strings and characters cannot contain a physical newline.

```ebnf
ordinary-string = "\"" , { <string-scalar> | <escape> } , "\"" ;
character-literal = "'" , ( <character-scalar> | <escape> ) , "'" ;
raw-string = "r\"" , <raw-line> , "\"" ;
multiline-string = "\"\"\"" , <raw-lines> , "\"\"\"" ;
interpolated-string = "$\"" , { <text-segment> | interpolation } , "\"" ;
interpolation = "${" , <expression-unit> , [ ":" , ( "d" | "x" | "X" ) ] , "}" ;
```

Ordinary and interpolated strings and character literals accept `\\`, `\"`, `\'`, `\n`, `\r`, `\t`, `\0`, `\xHH`, and `\u{H…}`. `\xHH` uses exactly two hexadecimal digits and denotes a Unicode scalar. `\u{H…}` uses one to six hexadecimal digits and rejects surrogate and out-of-range values. `\$` inserts a literal dollar sign. A character literal contains exactly one decoded Unicode scalar. A grapheme can consist of several scalars, so `'é'` is valid and a letter followed by a combining accent requires a string. `\0` is available as a character value. Strings reject decoded NUL because the bootstrap string ABI uses a NUL terminator.

`$"before ${expression} after"` introduces interpolation. `\${` inserts a literal delimiter. The lexer tracks nested braces and consumes quoted literals, comments, and nested interpolation inside expressions before matching the closing `}`. The Edition 1 compiler evaluates compile-time expressions and supports integer, Boolean, character, and static string values. Integer fields optionally use `:d`, `:x`, or `:X` for decimal, lowercase hexadecimal, or uppercase hexadecimal. The lexer reports the whole interpolated literal as `InterpolatedStringLiteral` so source formatting preserves its internal bytes.

Ordinary, raw, multiline, and interpolated strings produce immutable, static, NUL-terminated UTF-8 storage. Bare literals expose `Ptr` through the existing bootstrap ABI, and `String(literal)` explicitly constructs a `String` view of that storage. Adjacent string literals join at compile time, including across comment or whitespace trivia. `+` joins two static string values of the same type. The empty literal has a non-null address and zero payload bytes. `Null` represents an absent pointer.

`Syntax003` reports an unterminated literal, invalid escape, or character length other than one scalar. The narrow self-hosting translator retains its original literal subset. [Literal conformance tests](../../Tests/LiteralWorkflow.py) check the shared compiler, interpreter, and lexer.
