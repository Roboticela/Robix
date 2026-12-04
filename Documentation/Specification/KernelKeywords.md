# Edition 1 keyword registry

Use `python -B Bootstrap/Build.py keywords` to read the machine-readable registry from the same [kernel tables](../../Bootstrap/Include/Internal/Kernel.h) used by the lexer and compiler. Reserved words produce `ReservedKeyword` tokens and cannot bind ordinary declarations. Contextual spellings produce `Identifier` tokens and acquire special meaning at designated grammar positions. `Staged` records a spelling and intended role whose production or semantics belong to a later Phase 2 section.

| Word | Classification | Role and scope |
| --- | --- | --- |
| `Package` | Reserved | Begins a managed package source header. |
| `Import` | Reserved | Introduces a package dependency in source. |
| `Class` | Reserved | Introduces an object type declaration. |
| `Struct` | Reserved | Introduces a value aggregate declaration. |
| `Interface` | Reserved | Introduces a conformance contract. |
| `Type` | Contextual | Introduces a transparent named type alias in a declaration position. |
| `Ref`, `MutRef` | Contextual | Introduce shared and exclusive borrowed reference annotations on local bindings. |
| `Function` | Reserved | Introduces a callable declaration or function type. |
| `Constructor` | Reserved | Introduces object initialization. |
| `Destructor` | Reserved | Introduces deterministic object cleanup. |
| `Var` | Reserved | Introduces a fixed-type binding. Mutability is selected by the contextual `Mut` modifier. |
| `Const` | Reserved | Introduces a compile-time constant or constant generic parameter. |
| `This` | Contextual | Names the current receiver in member contexts and the same-class target in constructor delegation. |
| `Base` | Contextual | Selects the base receiver or base constructor in member and constructor contexts. Existing names such as `Class Base` are valid. |
| `If` | Reserved | Introduces a conditional branch governed by a Boolean predicate. |
| `Else` | Reserved | Selects the branch for a false predicate and can introduce a following `If`. |
| `While` | Reserved | Repeats a block while its Boolean predicate is true. |
| `Async` | Reserved, active | Prefix of a hosted named function declaration supplied by `Robix.Language.Async`. |
| `Await` | Reserved, active | Consumes work from an asynchronous function supplied by `Robix.Language.Async`. |
| `Return` | Reserved | Completes the current callable and supplies its result when required. |
| `Break` | Reserved | Cleans up exited scopes and leaves the innermost enclosing loop. |
| `Continue` | Reserved | Cleans up exited scopes and transfers to the innermost loop's condition or step. |
| `True`, `False` | Reserved | The two `Bool` literals. |
| `Null` | Reserved | The absent-pointer literal. |
| `Is` | Contextual | Tests a value against a type in an infix expression. |
| `As` | Contextual | Introduces a package import alias or requests an explicit conversion. |
| `Version`, `Edition` | Contextual | Introduce package header metadata. An import can also use `Version` to constrain the dependency. |
| `Source` | Contextual | Lists a sibling source file in a managed package entry. |
| `Unsafe` | Reserved | Marks an explicit boundary for operations requiring native or memory capabilities. |
| `Syntax` | Contextual | Introduces a syntax alias in a package and selects the syntax form of `Import`. Existing identifiers such as `Robix.Language.Syntax` retain their spelling and meaning. |
| `LanguageProfile` | Contextual | Selects a syntax profile in the source preamble. |

Structural introducers, literals, and loop-control spellings are reserved where ordinary lookup would compete with grammar recognition. Declaration-position aliases, receivers, and infix markers have contexts that distinguish them from names. Package extensions register identifiers through the syntax registry. The [modifier specification](Modifiers.md) covers contextual declaration and accessor positions.

At a recognized keyword position, `03.01` reports incorrect capitalization with the actual spelling, expected spelling, and a correction. The bootstrap can recover using the canonical keyword there. Ordinary names keep their written case. A declaration that uses an exact reserved spelling receives `Name002`. Encountering reserved staged syntax where the current grammar expects another token receives `Keyword001`.

The [keyword workflow](../../Tests/KeywordWorkflow.py) compares the registry with the real lexer, checks casing diagnostics in both execution tools, and exercises contextual and staged spellings.
