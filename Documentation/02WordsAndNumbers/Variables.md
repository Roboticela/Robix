# Variables

**CHAPTER 02 — WORDS AND NUMBERS**

## Read this first

- [Numbers](./Numbers.md)
- [Words](./Words.md)
- [Names](../01Start/Names.md)

## Overview

A variable is a named place that holds a value. The name is used in the program, while the value can be read or, when the declaration allows it, changed.

Robix variables can hold whole numbers, text, true-or-false values, decimal numbers, characters, lists, objects, and other types.

## Definition

A variable declaration has a name and a value. It may also have a declaration keyword and a type.

Common forms are:

```robix
Var name = value;
Let name: Type = value;
Const TYPE_NAME = value;
Int number = 10;
String text = "Hello";
```

The name follows its naming rule. The type describes what kind of value the variable holds.

## Syntax

```robix
Var <name> = <value>;
Let <name>: <Type> = <value>;
Const <Type> <CONSTANT_NAME> = <value>;
<Type> <name> = <value>;
```

Examples:

```robix
Var value = 42;
Let count: Int = 10;
Const Int MAX_ATTEMPTS = 3;
Bool enabled = True;
```

## Components

| Component | Meaning |
| --- | --- |
| `Var` | Flexible variable declaration |
| `Let` | Type-fixed variable declaration |
| `Const` | Named constant declaration |
| `<Type>` | The kind of value |
| `<name>` | A camelCase variable or binding name |
| `<CONSTANT_NAME>` | An UPPER_SNAKE_CASE constant name |
| `=` | Initializes or changes a value |

## Key differences

| Declaration | Value can change? | Type can change? |
| --- | --- | --- |
| `Var` | Yes | Yes |
| `Let` | Yes | No |
| `Const` | No | No |

## The common value types

### `Int`

Stores a whole number:

```robix
Int score = 10;
```

### `String`

Stores text:

```robix
String name = "Maya";
```

### `Bool`

Stores `True` or `False`:

```robix
Bool enabled = True;
```

### `Float`

Stores a decimal number with single precision:

```robix
Float speed = 2.5;
```

### `Double`

Stores a decimal number with more precision:

```robix
Double distance = 12.75;
```

### `Decimal`

Stores a decimal value for exact decimal work:

```robix
Decimal price = 19.99m;
```

### `Char`

Stores one character:

```robix
Char letter = 'A';
```

### `UInt`

Stores an unsigned whole-number value:

```robix
UInt count = 5;
```

## `Var`

`Var` creates a runtime-flexible variable. It can receive values of different types when the variable is declared flexibly.

Example:

```robix
Var value = 42;
value = "now text";
value = True;
```

The value changes, and the value's runtime type can change too.

Use `Var` for:

- A value that changes at runtime
- A value that changes type
- Dynamic application data
- A value whose current shape is not fixed

`Var` names use camelCase:

```robix
Var batteryLevel = 100;
batteryLevel = "unknown";
```

## `Let`

`Let` creates a type-fixed variable. The first value sets the name and type. Later values must have the same type.

Typed form:

```robix
Let count: Int = 10;
count = 20;
```

The type is `Int`, so `count` must continue to hold an integer.

The following is invalid:

```robix
Let count: Int = 10;
count = "ten";
```

The text `"ten"` does not match `Int`.

`Let` can be inferred from the first value:

```robix
Let name = "Maya";
```

The inferred type is `String`. A later string is valid, but a number or Boolean is not valid for that fixed type.

A `Let` variable can change its value. It cannot switch to a different type.

## `Const`

`Const` creates a named constant. Its name and value do not change.

```robix
Const Int MAX_ATTEMPTS = 3;
Const String APP_NAME = "Robix";
```

Constants use UPPER_SNAKE_CASE.

The compiler uses the constant's declared type and fixed value. Assignment to a constant is invalid.

```robix
MAX_ATTEMPTS = 5;
```

This is a compile-time error.

## Direct typed declarations

Robix also accepts a type before the variable name:

```robix
Int age = 12;
String name = "Maya";
Bool enabled = True;
```

Without `Var`, `Let`, or `Const`, the declaration creates a typed variable. Its naming style follows its use.

## Code example

Save this program as `Documentation/02WordsAndNumbers/Samples/Variables.rx`:

```robix
Package WordsAndNumbers.Variables;

Import Robix.Core;

Public Function Main() -> ExitCode {
    Var currentValue = 42;
    Let fixedNumber: Int = 10;
    Const Int MAX_ATTEMPTS = 3;
    String welcomeText = "Hello";

    Print(currentValue);
    currentValue = "now text";
    Print(currentValue);

    fixedNumber = 20;
    Print(fixedNumber);
    Print(welcomeText);
    Print(MAX_ATTEMPTS);
    Return ExitCode.Success;
}
```

The complete sample is [Variables.rx](./Samples/Variables.rx).

## Output

Running the program prints:

```text
42
now text
20
Hello
3
```

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `Var currentValue = 42;` creates a flexible variable.
2. `currentValue = "now text";` changes the runtime type from integer to text.
3. `Let fixedNumber: Int = 10;` creates an integer-fixed variable.
4. `Const Int MAX_ATTEMPTS = 3;` creates a fixed integer constant.
5. `String welcomeText = "Hello";` creates a directly typed variable.
6. `Return ExitCode.Success` finishes successfully.

## Run the program

```text
Robix Documentation/02WordsAndNumbers/Samples/Variables.rx
```

On Windows:

```text
Robix.exe Documentation\02WordsAndNumbers\Samples\Variables.rx
```

## Important notes

- `Var` is runtime-flexible.
- `Let` keeps the first or declared type fixed.
- `Const` is a fixed named constant.
- Variables are named values, not only `Var`, `Let`, and `Const`.
- Common types include `Int`, `UInt`, `Float`, `Double`, `Decimal`, `Bool`, `Char`, and `String`.
- Variable names use camelCase.
- Constant names use UPPER_SNAKE_CASE.
- Type names use PascalCase.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| A `Let` receives a different type | The binding has a fixed type | Give a value of the declared or inferred type |
| A `Const` is assigned again | Constants cannot change | Declare a `Var` or `Let` if a change is needed |
| A variable is missing a type | The declaration has no usable value or type | Add a type or initializer |
| A constant name uses camelCase | Constants use UPPER_SNAKE_CASE | Rename it, for example `MAX_ATTEMPTS` |

## Try this

1. Change `currentValue` from `42` to `"ready"`.
2. Change `currentValue` to `True` and print it.
3. Try assigning text to `fixedNumber` and read the type diagnostic.

## Related topics

- [Numbers](./Numbers.md)
- [Words](./Words.md)
- [True and False](./TrueAndFalse.md)
