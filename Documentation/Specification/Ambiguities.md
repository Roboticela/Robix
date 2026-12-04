# Edition 1 grammar ambiguity decisions

These dispositions follow the Phase 2 ambiguity checklist. The normative rules and examples are in the linked specifications.

| Item | Question | Disposition |
| --- | --- | --- |
| 50.01 | Angle opening | Type contexts consume generic arguments. Expression contexts keep comparison precedence. [Rule](Types.md) |
| 50.02 | Angle closing | Closing brackets end type arguments in a type context. Expressions use comparison precedence. [Rule](Types.md) |
| 50.03 | Nested closes and shifts | Nested type lists consume closing brackets individually. Expression shifts bind at their operator tier. [Rule](Operators.md) |
| 50.04 | Nullable annotation and error propagation | A type may end with a nullable suffix. A value expression may use postfix result propagation. [Rule](Errors.md) |
| 50.05 | Safe selection and nullable suffix | The contiguous safe selection token starts conditional member selection. The nullable suffix belongs to a type. [Rule](Nullability.md) |
| 50.06 | Callable arrows and map entries | A callable expression uses an arrow for its body. A map entry requires a colon between key and value. [Rule](Verification.md) |
| 50.07 | Construction and calls | The declaration resolved by the call determines construction or function invocation. [Rule](Expressions.md) |
| 50.08 | Type names and values | Type positions resolve type declarations. Expression positions resolve values or invocable declarations. [Rule](Types.md) |
| 50.09 | Contextual spelling | A contextual word remains an identifier outside its active position. [Rule](KernelKeywords.md) |
| 50.10 | Annotation and named argument colons | Declarations use a colon for an annotation. An argument selects named binding when it starts with a name and colon. [Rule](Functions.md) |
| 50.11 | Inheritance and delegation colons | A class header lists its base and interfaces. Its constructor uses the explicit This or Base initializer form. [Rule](Lifecycle.md) |
| 50.12 | Literal and index brackets | A literal starts an expression. After a receiver, brackets start indexing. [Rule](Expressions.md) |
| 50.13 | Imported operator spellings | Import resolution rejects duplicate or conflicting spellings. Imported infix forms use the fixed shift tier. [Rule](Operators.md) |
| 50.14 | Interactive termination | The session uses lexical balance and the submission grammar. It permits omission only for supported complete entries. [Rule](Interactive.md) |
| 50.15 | Else association | Braces are required. Else is bound to the If whose body just closed. [Rule](ControlFlow.md) |
| 50.16 | Ranges and dots | The lexer recognizes contiguous range operators before interpreting their dots as selection. [Rule](LexicalTokens.md) |
| 50.17 | Interpolation delimiters | The interpolation parser tracks its own brace balance and accepts nested expression delimiters. [Rule](StringLiterals.md) |
| 50.18 | Inference and overloads | Constraints and argument types determine the matching signature. Ambiguous sets are rejected. [Rule](Generics.md) |
| 50.19 | Extension import order | The profile and syntax imports establish grammar before dependent declarations and expressions. [Rule](SyntaxRegistry.md) |
| 50.20 | Frontend overlap | Both the C++ seed and the Robix translator exercise the shared subset. The public tools exercise Edition 1 rules through their shared frontend. [Rule](Verification.md) |
| 50.21 | Fallback and deferred forms | Reserved formats and unsupported syntax stay out of the accepted grammar. Each deferred capability stays with its designated phase. [Rule](CompilationUnits.md) |

## Deferred and excluded grammar

- Advanced `Compilation` and `Diagnostics` manifest blocks are reserved for Phase 49. [Configuration rules](ExecutionUnits.md)
- Final diagnostic numbering belongs to Phase 5. Edition 1 bootstrap codes are provisional. [Verification rules](Verification.md)
- The segmented interpolation token stream is reserved. Edition 1 emits a grouped interpolation token. [Lexical rules](LexicalTokens.md)
- `.rxu` and `.rx3d` remain reserved source roles. [Compilation units](CompilationUnits.md)
- Tuple destructuring and mutable or ownership-carrying callable captures are outside the accepted Edition 1 bootstrap grammar. Their existing binding and callable limits apply. [Bindings](Bindings.md) [Callables](Callables.md)
