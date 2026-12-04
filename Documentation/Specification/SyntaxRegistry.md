# Edition 1 package syntax registry

Run `python -B Bootstrap/Build.py syntax-registry` to inspect the compiler's registry as JSON lines. Each row identifies a form, its owning syntax namespace, its status, its registry version, and its edition. These namespaces resolve to the bundled `Robix.Language` package.

| Namespace under `Robix.Language` | Assigned syntax |
| --- | --- |
| `ControlFlow` | `For`, `In`, `Repeat`, `Loop`, `Do`, `When`, `RepeatWhile` |
| `Patterns` | `Match`, `Case`, `Default` |
| `DataTypes` | `Enum`, `Record`, `Union` |
| `Collections` | Collection literals and comprehensions |
| `Exceptions` | `Try`, `Catch`, `Finally`, `Throw`, `Rethrow` |
| `Resources` | `Using`, `Defer` |
| `Async` | `Async`, `Await`, `CancelTask`, `TaskScope`, `Mutex`, `Lock`, `Channel`, `ChannelSend`, `ChannelReceive`, `DetachTask` |
| `Iteration` | `Iterator`, `Yield` |
| `Contracts` | `Requires`, `Ensures`, `Invariant` |
| `Extensions` | `Extension` declarations |
| `Documentation` | `Explain` |
| `Testing` | `Test`, `Expect` |
| `Metaprogramming` | `CompileTime`, `Quote`, `Splice` |
| `Assembly` | `Asm` |
| `Interop` | `Extern`, `ForeignContract`, `AssemblyContract`, `DmaContract`, `Interrupt`, `Section` |

`Import Syntax Robix.Language.ControlFlow;` enables that namespace. `Import Syntax Robix.Language.ControlFlow.{For};` enables one form and its internal grammar, including `In`. Importing `In` alone enables no iteration statement. A syntax import leaves ordinary value and type lookup unchanged.

A compilation-unit entry can select `LanguageProfile Kernel;`, `LanguageProfile Standard;`, or `LanguageProfile Compatibility;` before imports and after any package header. Kernel requires explicit syntax activation. Standard activates bundled language syntax and keeps user-package syntax opt-in. Compatibility is the default and preserves existing `Import Robix.Language` programs and previously built-in forms such as `Enum`, `Try`, and `Asm`. A profile is local to its unit or package. A package's source parts inherit its entry's profile.

The registry distinguishes executable extensions, previously built-in forms, grammar parts, and staged forms. Staged entries reserve ownership in the registry and identify the feature when encountered in a syntax position. An inactive form reports `Syntax005` with an import suggestion. A selected staged form reports `Syntax006`. Ordinary declarations can retain spellings that the lexer does not reserve. Unknown profiles report `Syntax007`.

Edition 1 requires a bundled syntax version compatible with `^1.0.0`. A source can narrow the version constraint with `Version` on its syntax import. The loader checks both contracts and rejects incompatible versions before activating syntax. Profile selection and imports leave unsafe operations, extension contracts, and mandatory verification in force.

## Declarative extensions

`Syntax Name = Target;` registers an alias with the declaring package's qualified identity. The target is an approved declaration or statement template, or a previously declared value-returning function in expression position. A managed provider first declares `Extension Contract(NoAllocation, NoOwnership);`. Function-backed extensions use the provider's verified signature. The frontend rejects collisions with an active syntax spelling and requires explicitly selected custom syntax in the importer.

`Syntax Count = Type Int32;` adds a type-position spelling. The compiler resolves the type expression when it loads the defining package and applies the normal rules for every type position at use. The target may be a checked aggregate type, such as `Array<Int32, 2>`.

`Syntax Hidden = Modifier Private;` and `Syntax Slot = Member Var;` add spellings in class and struct bodies. Modifier spellings participate in the canonical order and conflict checks. Member spellings use the same field, constant, property, and function verification as their targets.

`Syntax Arm = Pattern Case;` adds a spelling for a match grammar token. Packages can alias `Case`, `Default`, `Where`, or `Is` in match patterns. Aliases keep the standard reachability, exhaustiveness, and guard rules.

`Syntax Times = Operator *;` gives an approved binary operator an additional spelling with the same precedence and checks. `Syntax Starting = Literal 6;` introduces a typed scalar constant in expression position. The defining package evaluates the literal once during verification.

A package can declare a grammar pattern such as `Pattern Brackets = "[", "]";`. Each quoted element must decode to exactly one source token. A pattern has a unique name in its declaring package and a maximum of 64 elements.

`Capture name: Type` gives one pattern element a typed binding. It accepts a scalar expression of the declared type or a single identifier when the type is `Identifier`. Names must be unique within the pattern. A scalar capture is followed by a comma, closing delimiter, or semicolon token so its expression has a known boundary.

`Optional(...)` consumes its group once when the leading token matches. `Repeat(...)` consumes its group zero or more times while the leading token matches. Groups begin with a literal token, and adjacent groups or elements cannot compete for that same leading token. A pattern supports up to seven nested groups and 64 elements in total.

`Expand Selected = Inputs => Transformer;` exports expression syntax under `Selected`. The verified transformer is a concrete scalar function in the defining package. Its parameters match the pattern's required captures in declaration order. The matcher consumes the pattern after the extension spelling and evaluates captures once in source order. Groups may contain extra captures, and a group can match at most 64 times per expansion.

`Expand Answer = Brackets => Quote { 40 + 2 };` constructs a scalar expression template. The compiler verifies the quoted expression when it expands the template. It uses the defining package's scope and the read-only expression subset. Caller locals are outside that scope. A quote contains at most 4096 source bytes.

`Splice(name)` inserts the typed value of a pattern capture into a quote. The captured expression runs once before expansion, even when the quote splices its value more than once. A splice must name a scalar capture with exactly one value at the use site. An absent capture or a repeated capture with several values produces `Pattern006`.

A quote can introduce immutable scalar bindings before its result expression. Each expansion has its own binding scope. A generated name cannot replace a caller's binding or a binding from another expansion. Repeating a generated name within one quote reports `Pattern007`.

A quote uses `Capture(name)` to read a caller binding designated by a pattern element of type `Identifier`. Only scalar bindings are eligible. The identifier resolves at the call site, before the quote's generated bindings are introduced. Unknown bindings and incompatible captures report `Pattern008`.

The declaring expansion owns its immutable quoted syntax. An invocation reads that template and owns its captured values for the duration of verification and lowering. Nested invocations use separate capture storage. The resulting scalar can leave the expansion, while the syntax and captures remain compiler data. Using `Quote` as a runtime value reports `Pattern009`.

Expansion substitutes the selected template at the use site. The normal declaration, statement, or expression parser then verifies the expanded form. Nested expansions use the same mechanism and share a limit of 64 nested expansions and 4096 total expansions. A diagnostic can identify the use site and the declaration that supplied the syntax. `Diagnostic Name = Warning, "message";` gives a package-owned diagnostic a qualified identifier. `Note` and `Suggestion` are also permitted. Packages cannot issue arbitrary compiler actions or suppress mandatory language errors.

The compiler resolves dependencies and checks package versions in import order before parsing the declarations that can use their syntax. Package validators and extension functions use the verified package contract and the normal semantic rules. This mechanism supports declarative aliases and verified functions. General syntax trees, typed grammar patterns, and quotation remain staged.

An attribute prefix begins with `@` followed by an identifier or a qualified name, such as `@Compact` or `@Acme.Policy.Compact`. The name must resolve to a registered attribute visible in the current syntax scope. The equivalent bracket form remains available for existing packages.

Parentheses enclose an attribute's arguments. Arguments are comma-separated and must match the attribute's arity. For example, `@MemoryBudget(4096)` applies a 4096-byte stack budget to a function. Package validator aliases declared without parameters accept zero arguments.

Named arguments use `Name: value`, as in `@MemoryBudget(Bytes: 4096)`. Positional arguments precede named arguments. Unknown names, repeated names, and arguments supplied more than once are errors.

Attribute arguments are checked at compile time. A stack budget requires a positive constant `UInt64` and accepts verified constant expressions, including calls to previously declared `Const Function` definitions. Runtime calls and arguments of incompatible types produce an attribute diagnostic.

`@MemoryBudget` applies to functions, including asynchronous functions, and concrete classes and structs. An aggregate budget limits the object layout and its member stack frames. Package validator attributes apply to Robix functions with bodies. An application outside the attribute's declared targets reports `Attribute002`.

Several compatible attributes may precede one declaration. The compiler checks them in source order and applies each contract to that declaration. The registered bracket and `@` forms may be mixed.

An attribute may be applied once to a declaration. Qualified names, selected names, and bracket forms identify the same registered attribute. A declaration can carry one explicit memory budget, through either `@MemoryBudget` or the corresponding directive. Independent package validators may constrain the same budget further. Duplicate attributes and conflicting explicit budgets report `Attribute005`.

A user declares an attribute schema with `Attribute Class Label(Function, Struct) { Var Text: String; Var Level: Int32; }`. The target list limits application to the named declaration kinds. Every field requires a constant scalar or string literal argument. Named arguments can reorder fields. A package can export an attribute class through ordinary imports.

Attribute classes describe metadata without changing execution. The compiler includes their applications in the LLVM IR named metadata `!robix.attributes`. Records contain the target kind and name, attribute name, and fields in declaration order with their types and evaluated values.

A managed extension can add `Validates RuleName` to a function-targeted attribute class to select one of its declared validators. Such an attribute runs the selected semantic check and retains its arguments as metadata. The extension must declare its contract, and privileged validators still require package trust.

A managed function attribute can request `Transforms Inline` or `Transforms NoInline`. Lowering emits the corresponding LLVM inlining policy after applying the normal source verification rules. Conflicting inlining policies on one function report `Attribute005`.

A trusted privileged package can register a function attribute with an allowlisted `Intrinsic` operation. `Intrinsic UnsignedMinimum` binds only a bodyless function with two `UInt32` inputs and a `UInt32` result, in the attribute's own package. The compiler generates the intrinsic call and verifies ordinary callers against that signature.
