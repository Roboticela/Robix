# Every Form

Every shape the parser can build, plus the spellings that share one shape. `Tokens.md` lists every token. This file lists every way those tokens combine. A box is checked only when the syntax page shows the smallest real sample, or says in one sentence that the parser does not build that shape yet.

## Tree kinds

These are the names in `AstKind`, in source order.

- [ ] `Missing` — The parser inserts this when an expression is missing. The reader does not type the word.
- [ ] `Module` — The whole file. The parser stores the file as this kind.
- [ ] `Package` — `Package Name;` or `Package Name { ... }` with an optional `Explain`.
- [ ] `Import` — `Import Name;` and `Import Name As Other;`.
- [ ] `Permissions` — `Permissions` followed by the permission list.
- [ ] `Attribute` — `@Name` and `@Name(...)` in front of a declaration or a parameter.
- [ ] `Explain` — `Explain { ... }` on a package or a function.
- [ ] `ExplainEntry` — One line inside `Explain`, such as `Description: "..."`.
- [ ] `Variable` — `Let`, `Var`, and a typed name.
- [ ] `Parameter` — One name in `()` , including `Mut`, `Params`, a default `=`, and a type parameter inside `<>`.
- [ ] `Function` — `Function`, parameters, `->` type, `Where`, `CallingConvention`, `Explain`, a `{ }` body, or a `=>` body. `Async`, `Iterator`, `Consteval`, and `Extern` are flags on this form.
- [ ] `Class` — `Class Name { ... }`.
- [ ] `Field` — A named field inside a type.
- [ ] `Constructor` — `Constructor(...)` and a named constructor that repeats the type name. A `:` clause can follow the parameter list.
- [ ] `Destructor` — `Destructor()` with an optional `:` clause.
- [ ] `EnumMember` — One name in an `Enum`, with optional `(...)` data and an optional `=` value.
- [ ] `Implement` — `Implement Name { ... }`.
- [ ] `Connect` — `Connect Name`.
- [ ] `TypeAlias` — `Type Name = Other;` and `Type Name<T> = Other;`.
- [ ] `Operator` — `Operator` with a sign, or `Operator "..."` with `Precedence`, `LeftAssociative` or `RightAssociative`, and a function.
- [ ] `Macro` — `Macro Name(...) { ... }`.
- [ ] `Extern` — `Extern Function` and the `Extern` modifier.
- [ ] `Block` — `{ ... }`. A lone `;` is also stored as a block.
- [ ] `If` — `If` with a condition, a body, and an optional `Else`. `Else If` is another `If`.
- [ ] `Match` — `Match` value `{ ... }`.
- [ ] `MatchArm` — A pattern, `=>`, then a block, a `Return`, or one expression.
- [ ] `Pattern` — The left side of a match arm or a `For` binding.
- [ ] `For` — `For` pattern `In` value, and the parenthesized form that uses `;` like `For (start; test; step)`.
- [ ] `While` — `While` condition body.
- [ ] `DoWhile` — `Do` body `While` condition `;`.
- [ ] `Repeat` — `Repeat` count body.
- [ ] `Loop` — `Loop` body.
- [ ] `Break` — `Break;`.
- [ ] `Continue` — `Continue;`.
- [ ] `Return` — `Return;` and `Return` value `;`.
- [ ] `Yield` — `Yield` value `;`.
- [ ] `Throw` — `Throw` value `;`.
- [ ] `Try` — `Try { }` with `Catch` and an optional `Finally`.
- [ ] `Catch` — `Catch`, `Catch (Type name)`, and `Catch (name)`.
- [ ] `Defer` — `Defer { }`.
- [ ] `Using` — `Using` value body, and `Using name =` value body.
- [ ] `Unsafe` — `Unsafe { }` as a statement and as a declaration.
- [ ] `Asm` — `ASM(` text or expression, then arguments `);`.
- [ ] `Goto` — `Goto` label `;`.
- [ ] `Label` — `Name:`.
- [ ] `Lock` — `Lock` value body.
- [ ] `ExpressionStatement` — An expression followed by `;`.
- [ ] `Name` — A name used as a value.
- [ ] `IntegerLiteral` — A whole number, including `0x`, `0b`, and `0o`.
- [ ] `FloatLiteral` — A number with a decimal point.
- [ ] `StringLiteral` — Quoted text. Flags mark raw, interpolated, and multiline.
- [ ] `CharLiteral` — One character in single quotes.
- [ ] `BooleanLiteral` — `True` and `False`.
- [ ] `NullLiteral` — `Null`.
- [ ] `ArrayLiteral` — `[` values `]`.
- [ ] `MapLiteral` — `{ "key": value }`.
- [ ] `SetLiteral` — `{` values `}` when the first item is not a `name:` or `"text":` pair.
- [ ] `RecordLiteral` — `{ name: value }` and an empty `{}`.
- [ ] `ObjectLiteral` — A name immediately followed by `{ ... }`.
- [ ] `Binary` — Two values and a sign between them, other than a range.
- [ ] `Unary` — A sign before a value, `Mut` before a value, and `++` or `--` after a value.
- [ ] `Ternary` — `test ? whenTrue : whenFalse`.
- [ ] `Call` — `name(arguments)`.
- [ ] `Member` — `value.name` and `value?.name`.
- [ ] `Index` — `value[index]`.
- [ ] `Range` — `..` and `..=`.
- [ ] `Cast` — The tree has this kind and the IR names it `Cast`. The parser does not build it. The page says that and does not invent a cast spelling.
- [ ] `TypeCheck` — `value Is Type` and `value Is Type name`.
- [ ] `Lambda` — `name =>` body, `(...) =>` body, `Function (...)` body, and `Async Function (...)` body.
- [ ] `Await` — `Await` value `;` and `Await` used as a prefix. `Await For` marks a `For` as awaiting.
- [ ] `Propagate` — A trailing `?` when the next token does not start another expression.
- [ ] `Unwrap` — A trailing `!`.
- [ ] `Assignment` — `=` and the update signs `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`.
- [ ] `Type` — A type name, `Type?`, `Type[]`, `A | B`, `[Element]`, `[Element; length]`, `(A, B)`, `{ name: Type }`, `Const`, `Mut`, and `Name<...>`.
- [ ] `Argument` — A call argument, a named `name: value`, a spread `...value`, and a record or map pair.
- [ ] `Constraint` — `Where Name: Type`.
- [ ] `Interpolation` — One `{ expression }` hole inside `$"..."`.
- [ ] `Test` — `Test` and a `Case` inside it.

## Patterns

- [ ] Tuple pattern — `(pattern, pattern)`.
- [ ] Discard — `_`.
- [ ] Literal pattern — a number, text, `True`, `False`, or `Null`.
- [ ] Range pattern — `..` and `..=` inside a pattern.
- [ ] Constructor pattern — `Name(pattern, pattern)`.
- [ ] Typed binding — `Type name`.
- [ ] Name pattern — a bare name.

## Numbers

- [ ] Decimal whole number.
- [ ] `0x` hexadecimal.
- [ ] `0b` binary.
- [ ] `0o` octal.
- [ ] Decimal point, the float form.
- [ ] Suffix `i8` means `Int8`.
- [ ] Suffix `i16` means `Int16`.
- [ ] Suffix `i32` means `Int32`.
- [ ] Suffix `i64` means `Int64`.
- [ ] Suffix `u` means `UInt8`.
- [ ] Suffix `u8` means `UInt8`.
- [ ] Suffix `u16` means `UInt16`.
- [ ] Suffix `u32` means `UInt32`.
- [ ] Suffix `u64` means `UInt64`.
- [ ] Suffix `f` means `Float32`.
- [ ] Suffix `f16` means `Float16`.
- [ ] Suffix `f32` means `Float32`.
- [ ] Suffix `f64` means `Float64`.
- [ ] Suffix `d` means `Double`.
- [ ] Suffix `m` means `Decimal`.

## Text

- [ ] `"..."` ordinary text.
- [ ] `'...'` one character.
- [ ] Raw text marked by the lexer as raw.
- [ ] `$"..."` interpolated text.
- [ ] Raw interpolated text.
- [ ] Multiline text.
- [ ] Escape `\n`.
- [ ] Escape `\r`.
- [ ] Escape `\t`.
- [ ] Escape `\0`.
- [ ] Escape `\\`.
- [ ] Escape `\"`.
- [ ] Escape `\'`.
- [ ] Escape `\u` with hex digits.
- [ ] Any other character after `\` is kept as itself.
- [ ] `{{` and `}}` inside interpolated text are a single brace.

## Comments

- [ ] `//` to the end of the line.
- [ ] `/*` until `*/`.

## Prefix signs

Each of these can stand before a value: `!`, `Not`, `-`, `+`, `~`, `*`, `&`, `++`, `--`, `Await`, and `Mut`.

- [ ] Prefix `!`
- [ ] Prefix `Not`
- [ ] Prefix `-`
- [ ] Prefix `+`
- [ ] Prefix `~`
- [ ] Prefix `*`
- [ ] Prefix `&`
- [ ] Prefix `++`
- [ ] Prefix `--`
- [ ] Prefix `Await`
- [ ] Prefix `Mut`

## Signs between two values

In the order the parser ranks them, lowest first.

- [ ] `? :` the conditional, rank 5.
- [ ] `??` rank 8.
- [ ] `||` and `Or` rank 10.
- [ ] `&&` and `And` rank 15.
- [ ] `|` rank 20.
- [ ] `^` rank 25.
- [ ] `&` rank 30.
- [ ] `==`, `!=`, and `Equal` rank 35.
- [ ] `<`, `>`, `<=`, `>=`, and `Is` rank 40.
- [ ] `<<` and `>>` rank 50.
- [ ] `..` and `..=` rank 55.
- [ ] `+` and `-` rank 60.
- [ ] `*`, `/`, and `%` rank 70.
- [ ] A custom operator uses its declared precedence, or rank 70 when no precedence was declared.

## After a value

- [ ] Call `()`.
- [ ] Index `[]`.
- [ ] Member `.`.
- [ ] Member `?.`.
- [ ] Postfix `++`.
- [ ] Postfix `--`.
- [ ] Unwrap `!`.
- [ ] Propagate `?`.
- [ ] Object `{ }` after a name.

## Assignment

- [ ] `=`
- [ ] `+=`
- [ ] `-=`
- [ ] `*=`
- [ ] `/=`
- [ ] `%=`
- [ ] `&=`
- [ ] `|=`
- [ ] `^=`

## Call arguments

- [ ] A plain expression.
- [ ] `name: value`.
- [ ] `...value`.
- [ ] `Out: value`, `In: value`, and `Clobber: value`. These are the names the argument parser accepts before `:`.

## Types

- [ ] A type name.
- [ ] `?` after a type, which may be repeated.
- [ ] `[]` after a type, which may be repeated.
- [ ] `[Element]`.
- [ ] `[Element; length]`.
- [ ] `A | B`.
- [ ] `(A, B)` and a name after a tuple element.
- [ ] `{ name: Type }`.
- [ ] `Const` before a type.
- [ ] `Mut` before a type.
- [ ] `Name<...>` including an integer argument such as a bit width.
- [ ] `Where Name: Type` after a function, with more than one constraint separated by commas.

## Parameters

- [ ] `Type name`.
- [ ] A name with no type.
- [ ] `Mut` before the parameter.
- [ ] `Params` before the parameter, with `Params<Type>` or `Params Type`.
- [ ] `name = value` as a default.
- [ ] `@Attribute` on a parameter.
- [ ] A parameter list stops with an error at 256 parameters. That limit is `RX140`.

## Modifiers

The parser accepts these in front of a declaration: `Public`, `Private`, `Protected`, `Internal`, `Abstract`, `Override`, `Virtual`, `Sealed`, `Final`, `Static`, `Partial`, `Async`, `Iterator`, `Consteval`, `Unsafe`, `Extern`, `Mut`.

- [ ] `Public`
- [ ] `Private`
- [ ] `Protected`
- [ ] `Internal`
- [ ] `Abstract`
- [ ] `Override`
- [ ] `Virtual`
- [ ] `Sealed`
- [ ] `Final`
- [ ] `Static`
- [ ] `Partial`
- [ ] `Async`
- [ ] `Iterator`
- [ ] `Consteval`
- [ ] `Unsafe`
- [ ] `Extern`
- [ ] `Mut`

## Explain lines

A name followed by `:` is an Explain entry. These four are the ones the checker names.

- [ ] `Description`
- [ ] `Input`, including `name = "..."` pairs.
- [ ] `Processing`
- [ ] `Output`
- [ ] Any other entry name the source uses is kept. The page lists the ones that appear in `Packages` and does not invent new ones.

## Tests

Section names: `Input`, `Constraint`, `Processing`, `Output`, `Case`.

Check names: `Assert`, `True`, `False`, `Equal`, `NotEqual`, `Greater`, `Less`, `GreaterEqual`, `LessEqual`, `Contains`, `Expect`, `Empty`, `NotEmpty`, `Null`, `NotNull`, `Fails`, `Show`.

- [ ] `Test` block.
- [ ] `Case` with a name or a string.
- [ ] `Input`
- [ ] `Constraint`
- [ ] `Processing`
- [ ] `Output`
- [ ] `Assert`
- [ ] `True`
- [ ] `False`
- [ ] `Equal`
- [ ] `NotEqual`
- [ ] `Greater`
- [ ] `Less`
- [ ] `GreaterEqual`
- [ ] `LessEqual`
- [ ] `Contains`
- [ ] `Expect`
- [ ] `Empty`
- [ ] `NotEmpty`
- [ ] `Null`
- [ ] `NotNull`
- [ ] `Fails`
- [ ] `Show`

## Statements that share a page with a keyword

- [ ] A condition may wear parentheses or not: `If (test)` and `If test`.
- [ ] A body may be a block or one statement.
- [ ] `Else If` chains.
- [ ] An empty `;` inside a block is skipped.
- [ ] `Await For` is a `For` with the await flag set.

## Declarations the item parser accepts

In this order after attributes and modifiers: `Test`, `Package`, `Import`, `Permissions`, `Let` and `Var`, `Const`, `Operator`, `Macro`, `Type`, `Implement`, `Connect`, a type declaration, `Extern`, `Function`, a typed tuple binding, `Unsafe`, `Defer`, `Goto`, `ASM`, a typed variable, then a statement.

- [ ] Typed tuple binding.
- [ ] Typed variable that is not `Let` or `Var`.
- [ ] `Implements` as the keyword the lexer accepts beside `Implement`.
- [ ] `Service` and `Trait` beside `Class`, `Struct`, `Interface`, and `Enum`.
- [ ] `Base` and `This` as names inside a type.
- [ ] `Ref` as a name the expression parser accepts in a primary position.
- [ ] `CallingConvention` followed by a name, as in `CallingConvention C`.
- [ ] `ASM` argument labels `Out`, `In`, and `Clobber`.
