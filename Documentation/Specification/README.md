# Formal grammar infrastructure

The [source encoding and character model](SourceEncoding.md) defines the UTF-8 input and coordinate rules used by the grammar.

The [lexical token model](LexicalTokens.md) defines token kinds, trivia, maximal munch, and recovery.

The [identifier and naming rules](NamingRules.md) define valid names, case-sensitive lookup, and role-specific diagnostics.

The [kernel keyword registry](KernelKeywords.md) defines reserved and contextual spellings and their implementation status.

The [modifier specification](Modifiers.md) defines contextual positions, visibility, modifier order, and diagnostics.

The [package syntax registry](SyntaxRegistry.md) defines syntax ownership, source profiles, explicit activation, and compatibility.

The [comments specification](Comments.md) defines comment trivia, documentation extraction, and formatting preservation.

The [numeric literal specification](NumericLiterals.md) defines integer bases, contextual types, floating notation, and range diagnostics.

The [string and character specification](StringLiterals.md) defines escaping, static storage, concatenation, and interpolation.

The [package and import specification](PackageImports.md) defines package identity, source assembly, import discovery, symbol lookup, and visibility.

The [compilation-unit specification](CompilationUnits.md) defines source roles, declaration ordering, and standalone and script entry points.

The [binding and initialization specification](Bindings.md) defines variable declarations, assignments, constant expressions, and constant functions.

The [type grammar specification](Types.md) defines aliases, type arguments, reference annotations, arrays, and callable signatures.

The [primitive type specification](Primitives.md) defines scalar representations, bounds, layout queries, text views, and nonreturning functions.

The [expression specification](Expressions.md) defines expression forms, indexing, calls, assignment, and evaluation order.

The [operator table](Operators.md) defines precedence and association. The [numeric semantics](Arithmetic.md) define arithmetic policies, rounding, shifts, and numeric conversions.

The [equality and conversion specification](Equality.md) defines structural equality, identity, hashing, ordering, and checked conversions.

The [block and statement specification](Blocks.md) defines lexical scopes, terminators, reachable statements, and cleanup.

The [control-flow specification](ControlFlow.md) defines conditional branches, loop forms, and verified loop exits.

The [named function specification](Functions.md) defines signatures, argument binding, overloads, and forward declarations.

The [callable specification](Callables.md) defines anonymous functions, scalar capture, and callable representation.

The [class declaration specification](Classes.md) defines class members, access, initialization syntax, and inheritance declarations.

The [object lifecycle specification](Lifecycle.md) defines constructor selection, initialization, and supported cleanup paths.

The [struct specification](Structs.md) defines value copying, layout, and interface views.

The [interface and inheritance specification](Interfaces.md) defines member conformance, projections, override rules, and dispatch.

The [property specification](Properties.md) defines accessors, assignments, indexers, and visibility.

The [generics specification](Generics.md) defines substitution, inference, defaults, and constraints.

The [nullability specification](Nullability.md) defines nullable representations, safe access, narrowing, and coalescing.

The [ownership and memory specification](Ownership.md) defines transfers, borrows, allocation provenance, and cleanup.

The [memory growth specification](MemoryGrowth.md) defines tracked storage, bounded retention, summaries, and budgets.

The [native access specification](NativeAccess.md) defines raw pointer operations, unsafe scopes, and native layout.

The [enumeration specification](Enumerations.md) defines enum declarations, member values, and storage.

The [error specification](Errors.md) defines typed exception delivery, rethrow, and fatal termination.

The [execution-unit specification](ExecutionUnits.md) defines hosted entry points, test-source selection, and bootstrap manifests.

The [interactive specification](Interactive.md) defines submission completeness, session commands, and declaration persistence.

The [verification specification](Verification.md) defines the frontend order, diagnostic evidence, and grammar disambiguation.

This directory contains the accepted Edition 1 grammar and semantic contracts under grammar version 1.0. The C++ bootstrap and the self-hosted Robix stages use this specification within their implemented scope. The [Phase 2 acceptance record](../Phase2Acceptance.md) identifies the verification evidence, the [Phase 1 acceptance record](../Phase1Acceptance.md) records the foundation, and the [grammar ambiguity record](Ambiguities.md) lists resolved and deferred forms.

## EBNF notation

Each production occupies one line in the form `K001 production-name = expression ;`. Names use lowercase hyphenated words. The numeric rule identifier stays stable when its name or text is clarified. `L` identifies lexical productions, `K` identifies kernel productions, `C` identifies contextual syntax, `P` identifies package grammar, and `S` identifies semantic rules. Assign new identifiers when adding rules and retain retired identifiers in the specification history.

| Notation | Meaning |
| --- | --- |
| `"text"` | Exact, case-sensitive terminal token using JSON string escapes |
| `production-name` | Reference to a named nonterminal |
| `a , b` | Sequence |
| `a \| b` | Alternatives, with sequence binding more tightly |
| `( a )` | Group |
| `[ a ]` | Optional expression |
| `{ a }` | Zero or more repetitions |
| `@"word"` | Contextual terminal, recognized only at this position |
| `<unit>` | Token class or delegated parser result supplied by the surrounding implementation |

`#` starts a whole-line grammar comment. Entry points consume the entire example token stream. Use right recursion for recursive rules. `Conformance.json` requires one accepted and one rejected example per production. Examples of delegated units use the explicit `<unit>` tokens to exercise entry selection without claiming to validate their internal grammar.

## Entry points and validation layers

| Input | Entry point | Binding in Edition 1 |
| --- | --- | --- |
| `.rx` | `source-file` | Shared verified frontend parses the source unit in its selected executable, library, package, or script mode. |
| `.test.rx` | `test-file` | The test runner consumes optional leading directives and passes the source unit to the shared frontend. |
| `.rxp` | `configuration-file` | The manifest lexer supplies names, quoted strings, and delimiters. The bootstrap parser applies role-specific member rules and rejects malformed values. |
| REPL statement or expression | `interactive-statement` or `interactive-expression` | The REPL classifies the submission before passing it to shared verification. `:Eval` is recognized in the expression entry only. |
| Selected package extension | `package-extension` | The package registry delegates to the declarative extension parser after explicit selection. |

Lexical grammar describes recognized tokens. The kernel grammar defines their arrangement. Semantic rules apply after structural matching. `S001` requires `.rxp` members to be permitted in their enclosing role and singleton members to be unique. Conformance exercises the real bootstrap manifest parser for this rule. Package-defined productions live separately and do not change the default kernel grammar. Package extensions still pass shared verification.

An edition governs source compatibility. Compatible grammar clarifications and additive rules can advance the grammar revision within an edition. A change that rejects or reinterprets previously valid source requires a new edition or explicit opt-in. Both implementations use the same rule identifiers and fixtures. Run `python -B Bootstrap/Build.py specification-check` to verify the registry. Full bootstrap verification runs the same check.

| Delegated entry | Accepted source example | Rejected source example |
| --- | --- | --- |
| `source-file` | `Function Main(): Int32 { Return 0; }` | `Function Main(): Int32 { Return 0 }` |
| `test-file` | `Function Main(): Int32 { Return 0; }` in `Smoke.test.rx` | A `Smoke.test.rx` containing only `// TestKind Unit` |
| `interactive-statement` | `Var value = 1;` | `Var value = ;` |
| `interactive-expression` | `:Eval 1 + 2` | `:Eval 1 +` |
| `package-extension` | `Syntax Unless = If;` under an authorized package extension contract | `Syntax Unless = Missing;` with no matching template or function |
