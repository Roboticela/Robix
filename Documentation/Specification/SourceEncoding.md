# Source encoding and character positions

Edition 1 source and configuration use UTF-8. An optional UTF-8 BOM is accepted once, at byte zero. It contributes to byte offsets and occupies no character or display column. The compiler rejects malformed UTF-8, including overlong encodings, surrogate encodings, truncated sequences, and values above `U+10FFFF`. UTF-16 and other encodings require conversion before use.

- **Source characters.** Unicode scalars are allowed in comments subject to the disallowed-character policy. The Edition 1 source lexer accepts ASCII tokens, including printable ASCII string and character literals. `.rxp` quoted strings use JSON syntax and may contain Unicode scalar values. UTF-8 source acceptance does not settle the future representation of Robix strings.
- **Identifiers.** ASCII letters and underscore may begin an identifier. ASCII digits may follow. Unicode identifiers, including homoglyphs and combining marks, are rejected in token positions. Names compare exactly, with no Unicode normalization or confusable folding. Existing advisory case diagnostics still apply to ASCII names.
- **Invisible and direction-changing text.** Raw source rejects NUL and other C0/C1 controls except tab, LF and CRLF, plus Unicode noncharacters and the fixed set of invisible and formatting ranges in [`SourceEncoding.h`](../../Source/SourceEncoding.h). This restriction includes comments and quoted source text. The Python build readers apply the same rule.
- **Whitespace and EOF.** Only space, horizontal tab, LF, and CRLF are lexical whitespace. LF and CRLF each advance one logical line. An isolated CR is an encoding error. EOF is the physical end of bytes, with no synthesized token or newline. A line comment may end at EOF. An unfinished block comment, literal, or grammar construct still produces a diagnostic. A trailing newline is optional.

## Diagnostic coordinates

Source-backed compiler JSON spans carry zero-based `ByteStart` and exclusive `ByteEnd` offsets into the original file. `Line` and `Column` start at one. A logical column counts Unicode scalars, including a tab as one character. `DisplayColumn` uses the rendered excerpt, with tabs expanded at four-column stops. Terminal excerpts escape multibyte scalars as `\u{…}` and malformed bytes as `\x{…}` so carets never split a UTF-8 sequence or depend on the terminal font. Literal contents remain redacted. A diagnostic at EOF can have an empty byte span. Compiler errors use `Encoding001` for encoding and prohibited source characters and `Encoding004` for a valid non-ASCII scalar in an ASCII token position.

The [encoding conformance checks](../../Tests/EncodingWorkflow.py) cover the compiler, interpreter, self-hosted translator, package imports, test runner, and manifest reader.
