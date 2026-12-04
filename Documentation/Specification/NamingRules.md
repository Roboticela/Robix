# Edition 1 identifiers and naming rules

At the character level, the identifier production is `identifier-start , { identifier-continuation }`. A start is an ASCII letter or `_`. A continuation is an ASCII letter, `_`, or a decimal digit. This corresponds to `[A-Za-z_][A-Za-z0-9_]*`. Digits may follow the first character and do not introduce a new case requirement. Unicode identifiers and escaped identifiers are outside the Edition 1 source grammar. Lookup uses the exact spelling, including case. For example, `status` and `Status` refer to different names.

An ordinary declaration cannot bind a [reserved keyword](../../Bootstrap/Include/Internal/Kernel.h). The lexer and both compiler stages use the same reserved vocabulary. A contextual word can be an identifier outside its modifier position. For example, `Mut` can be a local name in `Var Mut = 1;`, while `Mut Var` starts a mutable declaration. A standalone `_` is reserved and does not discard a value. `_temporary` meets the identifier grammar and receives the usual style diagnostic for its role.

`Syntax` remains contextual in Edition 1 because `Robix.Language.Syntax` is an existing public namespace. A managed package can use `Syntax` to introduce an alias where the extension grammar expects one.

| Role | Naming convention | Examples |
| --- | --- | --- |
| Variables, parameters, fields | camelCase | `itemCount`, `offset2` |
| Constants | UPPER_SNAKE_CASE | `DEFAULT_SIZE`, `MAX_64` |
| Types, functions, methods, properties | PascalCase | `Request`, `ReadHeader`, `BufferSize` |
| Type and constant generic parameters | PascalCase | `T`, `Element`, `Capacity` |
| Packages, namespaces, modules | PascalCase per segment | `Robix.Core`, `Network.Messages` |

Constants begin with an uppercase letter. A single underscore may separate groups of uppercase letters and digits. Leading, trailing, and repeated underscores fail the style convention. camelCase and PascalCase names omit underscores. Consecutive uppercase letters in those names must represent a recognized abbreviation. The scanner separates the first capital of a following word, allowing names such as `ReadHTTPStatus`, `DecodeUTF8`, and `httpCode`. The [naming registry](../../Bootstrap/Include/Internal/Naming.h) contains the recognized acronyms and technical abbreviations. It also contains expansion suggestions for unclear shorthand such as `cfg` and `tmp`.

Compiler-generated names may use private IR syntax such as `%` or `$`, which source identifiers cannot contain. The REPL selects a fresh inspection name against its current bindings. The test harness's `SubjectMain` is a source-visible entry alias. Foreign symbols preserve their external spelling, including names introduced by `Extern` with a calling convention or `[ExternalName]`. Robix parameters on those declarations still follow Robix conventions. Instruction text and labels inside assembly follow their selected assembler's naming rules.

Invalid syntax, reserved names, and standalone `_` produce errors. Role style, unclear shorthand, and likely case mistakes produce advisory `03.xx` diagnostics. The compiler offers a corrected spelling where the scanner can form a valid suggestion. It preserves the declared symbol and gives ordinary references exact-case lookup. The [identifier workflow](../../Tests/IdentifierWorkflow.py) checks compiler and interpreter agreement.
