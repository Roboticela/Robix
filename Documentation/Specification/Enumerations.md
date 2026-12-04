# Edition 1 enumerations

`Enum` is supplied by `Robix.Language.DataTypes`. The compatibility profile accepts the legacy spelling, and the kernel profile requires `Import Syntax Robix.Language.DataTypes.{Enum};`. An enumeration is a nominal type. Write `Type.Member` to obtain a value.

Declare an underlying type with `Enum State: UInt8 { Ready, Done }`. The compiler accepts signed and unsigned fixed-width integer types from 8 through 64 bits. Omitting the type uses `Int32`. That underlying type determines the value representation, field width, alignment, and array element width.

An explicit member value is a compile-time expression of the underlying type. The first implicit value is zero. A later implicit value is one greater than the immediately preceding value and must fit the representation. An explicit value can follow a maximum-valued member. Types and members use PascalCase. Duplicate member names are errors. Different names can alias one value, so aliases compare equal and hash to the same value. Edition 1 has no implicit enum-to-integer conversion.

`Flags Enum` defaults to `UInt32` and accepts any unsigned fixed-width integer representation. Every member supplies a mask. A nonzero power of two introduces a flag, zero represents no flags, and a composite mask uses previously declared bits. Equal masks can have aliases. Flags of the same nominal type support `&`, `|`, `^`, and the corresponding compound assignments. `~` complements only the bits declared by the flag enumeration. `Enum002` identifies invalid flag declarations.

## Records

`Record Point(x: Int32, y: Int32);` declares a nominal value aggregate. Each header entry generates one public read-only field. Member selection reads the generated property by value. Declaration order determines field layout. The kernel profile requires `Import Syntax Robix.Language.DataTypes.{Record};`. `Record Marker();` declares a record with no fields. `Record001` identifies duplicate or incomplete field declarations.

The constructor takes exactly one argument per field. It accepts positional arguments in header order or named arguments and evaluates them in source order. Two records of the same type compare by their field values. `Hash(record)` combines the hashes of the declared fields in order. Both operations use the underlying field contracts.

## Tagged unions

`Union Progress { Pending; Finished; }` declares a nominal type with distinct variants. Each variant has a tag assigned in declaration order. A variant without a payload is constructed by its qualified name, for example `Progress.Pending`. Equality on unions of the same type distinguishes these tags. The kernel profile requires `Import Syntax Robix.Language.DataTypes.{Union};`.

`Union Reading { Missing; Present(Int32); }` gives `Present` a typed payload. Construct it as `Reading.Present(value)`. The constructor checks the value against the declared scalar or enum type. A union is a copyable value, and its equality and hash operations account for the selected payload. Destructible objects and references cannot be payloads.

The bootstrap lowers a union to a native aggregate whose first field is a zero-based 32-bit discriminant. Each distinct payload type contributes a separate native field, in order of first declaration. Variants of the same payload type share that field. Constructors zero all inactive fields before writing the active field. The target ABI determines padding and alignment, and `SizeOf` and `AlignOf` report the resulting layout.

## Match

The kernel profile activates matching with `Import Syntax Robix.Language.Patterns.{Match};`. A match evaluates its subject once. It tests its `Case` branches in source order and executes only the selected branch. A statement uses a block per branch. An expression uses `=> value;`, with a common copyable result type. A final `Default` branch handles other values. A `Case` or another `Default` after the default branch receives `Match002`.

A literal pattern compares its value using ordinary equality. A range pattern includes its lower bound. `start ..< end` excludes the upper bound, while `start ..= end` includes it. Bounds and subject have the same integer or `Char` type. Reversed bounds match no value. The check uses comparisons and does not increment the upper bound.

`Case Is T` applies the ordinary type predicate. With a dynamic `Let` subject it compares the current runtime tag. With a nullable subject `Case Is T` tests for presence of its element type. Dynamic subjects require type patterns or `Default`.

For a union subject, `Case Variant(payload)` tests the discriminant and binds the payload in the selected branch. A payload-free variant is written as `Case Variant`. This pattern uses the variant name directly. A qualified union constructor in a value pattern compares the entire constructed value.

`Where (condition)` adds a Boolean guard to a `Case`. It executes only after the pattern matches and can read its bindings. A false guard continues to the next branch. A default branch has no guard.

A payload binding is immutable and belongs to one branch, including that branch's guard. A branch cannot redeclare an existing local or allocation as its payload binding. A sibling branch may reuse the same name for its own payload. The binding is unavailable after the match.

Matching a cell payload with `Match (ReadCell(owner))` or `Match (ReadRef(loan))` reads a scalar copy and keeps ownership with the original binding. A match cannot consume or return an owned value or copy a loan. Statement branches retain the normal scope and cleanup rules, including the restriction on transfers of outer owners from conditional scopes.

`Case Present(Ref(loan))` borrows the selected value from branch-local snapshot storage. The loan can be used in the guard and branch and cannot leave them. Destructuring a scalar normally copies it. `Move`, `Mut`, and `MutRef` modes are rejected because a union does not expose independent owners or mutable locations for its payloads.

An unguarded `Default` covers remaining values. A match can omit it when both Boolean values, all union discriminants, or a statically certain type pattern are covered without guards. Guards never count toward coverage. Other omitted defaults report `Match006`.

`Match007` identifies an already covered literal or variant, a branch following complete coverage, a statically impossible type pattern, or an empty literal range. Guarded cases can be followed by another case for the same value because a guard can fail.

Records lower to structural values, enums to fixed-width integers, and unions to tagged aggregates. Matching branches use the verified Boolean pattern and guard results. A statement arm lowers through ordinary scope cleanup. An expression shares a typed result slot, and every returning arm fills it before the join. The program tools verify the lowered module before execution.
