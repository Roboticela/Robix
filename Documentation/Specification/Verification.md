# Edition 1 verification and diagnostic boundaries

The typed intermediate instruction body verifies ownership operands, memory-access types and alignment, and conditional branch operands before emission. A source verification failure produces no LLVM artifact. Native compilation and textual IR export verify the generated module before optimization or output.

## Verification order

1. Validate source encoding and lex the file. Check source roles and process the package entry, profile, and imports before parsing code that uses extension syntax.
2. Load eligible dependencies and register their versioned syntax, functions, and validators. Resolve each enabled alias before parsing the expanded form. The normal parser checks that form and records the source and provider locations on failures.
3. Process declarations in source order. Bind symbols and check declared types, visibility, generic constraints, overload signatures, and call arguments. An explicitly forwarded signature is checked again when its body is defined.
4. Verify expression types and initialized storage. Build control-flow edges while checking guarded operations, scope exits, return paths, ownership transfers, active loans, and mandatory releases. A typed exception also exits the protected scopes that precede its destination.
5. Apply package validators and check memory contracts, estimated stack growth, and reachable call summaries on the verified representation. Apply compiler-only warning policy at its declared source position. Mandatory errors are shared by both tools.
6. Publish IR only after source verification succeeds. The compiler and interpreter verify the emitted LLVM module before linking or execution. Intermediate instructions built during frontend checking remain private to the failed compilation.

## Diagnostics

The lexer reports malformed input and literal failures with their source spans. The parser identifies the unexpected token and, when known, the expected token and a suggested correction. A semantic error records the violated contract, primary source span, and available supporting spans. In particular, transfers preserve the allocation origin and prior moves or releases, and syntax expansions retain the provider declaration. The compiler stops processing the invalid unit when continuing would depend on a failed parse or binding.

| Area | Diagnostic families | Contract |
| --- | --- | --- |
| Source and literals | `Encoding`, `Lexical`, `Numeric` | Encoding, invalid tokens, range, and literal syntax |
| Syntax and names | `Syntax`, `Name`, `Binding` | Expected tokens, invalid declarations, identifiers, and binding rules |
| Imports and extension names | `Package`, `Syntax` | Import ordering, resolution, activation, versions, and conflicts |
| Types and calls | `Type`, `Call`, `Conversion`, `Generic`, `Expression` | Type and overload matching, returns, conversions, constraints, and operators |
| Objects | `Class`, `Interface`, `Lifecycle` | Inheritance, conformance, initialization, and cleanup |
| Memory and native execution | `Null`, `Ownership`, `Borrow`, `Atomic` | Presence, active loans, live owners, and atomic ordering |

Machine-readable diagnostics keep severity, code, message, expected and actual values, suggestion, primary location, and related locations as separate fields. Runtime fatal diagnostics can attach call frames. `Robixc` emits `Exit001` for a raw integer application entry, while `Robix` omits that warning. Neither tool bypasses mandatory source and module verification.

Memory-growth verification reports `Growth006` for budget violations, `Growth007` for unresolved growth, and `Growth008` for a violated allocation-effect contract. A stack budget failure names the function and includes its estimated bytes and the configured limit.

Raw operations and unsafe native calls outside an unsafe boundary report `Unsafe001` with the operation and suggested boundary. `Unsafe002` identifies a missing hardware permission. `Unsafe003` identifies an unsafe boundary in a managed package.

The parser can recover from missing semicolons at unambiguous statement boundaries within function bodies. It reports up to eight such recoveries before stopping at the next error. A recovered unit still fails verification and cannot produce an artifact.

Built-in language diagnostics reference the applicable specification section and repository document. The JSON renderer exposes those fields under `Specification`. The text renderer prints a specification line after the diagnostic and any suggested correction.

Edition 1 bootstrap codes are provisional. `Bootstrap/Build.py diagnostic-registry` lists the diagnostic families and their specification references. Phase 5 owns final numeric assignments and reconciliation. Machine-readable diagnostics expose the provisional status in `CodeStatus`.

## Grammar compatibility checks

Type positions parse angle brackets as type arguments and split nested closing brackets where necessary. Expressions use the normal comparison and shift precedence. Call sites resolve known type names and function names through their separate declaration rules. The argument parser recognizes a name followed by a colon only at the start of an argument. A colon in a declaration supplies a type or base, and constructor delegation uses the constructor's `This` or `Base` initializer form.

At the start of an expression, brackets introduce a literal array when the syntax profile permits it. After a completed receiver, brackets select an index. Nullable type notation follows a type. The contiguous `?.` token selects conditional member access, and `??` supplies a fallback. The lexer recognizes `..<` and `..=` before treating their dots as member selection. A string interpolation expression is delimited by its own balanced braces. A conditional body requires braces, and `Else` attaches to the `If` whose body has just closed.

A map entry uses `:` between the key and value. A value expression can invoke an anonymous function with its own `:` type annotation and `=>` expression body. A map key followed by `=>` reports `Collection004`.

Contextual names keep their ordinary spelling outside their active positions. Imports establish their syntax before declarations use it. Separate compiler and interpreter conformance runs check that both use the same shared frontend.

The bootstrap verification suite also compares the C++ seed and the Robix self-hosted translator on their shared source subset. Each fixture asserts expected acceptance or rejection in both paths. For the self-hosted translator, acceptance includes checking the emitted C with the host compiler. Grammar outside that subset is covered by Edition 1 compiler and interpreter conformance cases.
