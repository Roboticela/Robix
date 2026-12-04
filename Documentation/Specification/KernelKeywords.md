# Edition 1 keyword registry

Use `python -B Bootstrap/Build.py keywords` to read the machine-readable registry from the same [kernel tables](../../Source/Kernel.h) used by the lexer and compiler. Reserved words produce `ReservedKeyword` tokens and cannot bind ordinary declarations. Contextual spellings produce `Identifier` tokens and acquire special meaning at designated grammar positions. `Staged` records a spelling and intended role whose production or semantics belong to a later Phase 2 section.

| Word | Classification | Role and scope |
| --- | --- | --- |
| `Package` | Reserved | Begins a managed package source header. |
| `Import` | Reserved | Introduces a package dependency in source. |
| `Class` | Reserved | Introduces an object type declaration. |
| `Struct` | Reserved | Introduces a value aggregate declaration. |
| `Interface` | Reserved | Introduces a conformance contract. |
| `Type` | Contextual, staged | Introduces a named type alias in a declaration position. The type-system section specifies its grammar and semantics. |
| `Function` | Reserved | Introduces a callable declaration or function type. |
| `Constructor` | Reserved | Introduces object initialization. |
| `Destructor` | Reserved | Introduces deterministic object cleanup. |
| `Var` | Reserved | Introduces a fixed-type binding. Mutability is selected by the contextual `Mut` modifier. |
| `Const` | Reserved | Introduces a compile-time constant or constant generic parameter. |
| `This` | Contextual, staged | Names the current receiver in member contexts and the same-class target in constructor delegation. |
| `Base` | Contextual, staged | Selects the base receiver or base constructor in member and constructor contexts. Existing names such as `Class Base` are valid. |
| `If` | Reserved | Introduces a conditional branch governed by a Boolean predicate. |
| `Else` | Reserved, staged | Selects the branch for a false predicate. Branch grammar and association are defined in 2.21. |
| `While` | Reserved | Repeats a block while its Boolean predicate is true. |
| `Return` | Reserved | Completes the current callable and supplies its result when required. |
| `Break` | Reserved, staged | Leaves the innermost enclosing loop. The control-flow and resource sections define its cleanup. |
| `Continue` | Reserved, staged | Begins the next iteration of the innermost loop. The control-flow and resource sections define its cleanup. |
| `True`, `False` | Reserved | The two `Bool` literals. |
| `Null` | Reserved | The absent-pointer literal. |
| `Is` | Contextual, staged | Tests a value against a type in an infix expression. Section 2.19 defines binding and Section 2.30 defines narrowing. |
| `As` | Contextual, staged | Requests a conversion in an infix expression. Section 2.19 defines binding and conversion is specified with the relevant types. |
| `Unsafe` | Reserved | Marks an explicit boundary for operations requiring native or memory capabilities. |
| `Syntax` | Contextual | Introduces a syntax alias in a selected package. Existing identifiers such as `Robix.Language.Syntax` retain their spelling and meaning. |

The review reserves structural introducers, literals, and loop-control spellings where ordinary lookup would compete with grammar recognition. Declaration-position aliases, receivers, and proposed infix markers have contexts that distinguish them from names. Package extensions register their own identifiers and do not add core token kinds or alter the reserved-word registry. Existing `Async` and `Await` reservations stay staged. Contextual modifiers and the remaining accessor policy are covered by section 2.06.

At a recognized keyword position, `03.01` reports incorrect capitalization with the actual spelling, expected spelling, and a correction. The bootstrap can recover using the canonical keyword there. Ordinary names keep their written case. A declaration that uses an exact reserved spelling receives `Name002`. Encountering reserved staged syntax where the current grammar expects another token receives `Keyword001`.

The [keyword workflow](../../Tests/KeywordWorkflow.py) compares the registry with the real lexer, checks casing diagnostics in both execution tools, and exercises contextual and staged spellings.
