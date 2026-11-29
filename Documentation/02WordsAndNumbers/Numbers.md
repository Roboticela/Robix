# Numbers

**CHAPTER 02 — WORDS AND NUMBERS**

## Read this first

- [Welcome](../01Start/Welcome.md)
- [Installation](../01Start/Install.md)
- [Your First Robix Program](../01Start/Hello.md)
- [Run a Robix Program](../01Start/Run.md)
- [Names](../01Start/Names.md)

## Overview

A whole number is a number without a decimal point. In Robix, a whole number is commonly stored with the `Int` type.

Examples include `0`, `12`, `-5`, `100`, and `5000`.

## Definition

`Int` is the name of a whole-number type. A value of type `Int` can be stored, read, compared, and used in calculations.

## Syntax

```robix
Int <name> = <whole-number>;
```

The equals sign assigns the value on the right to the name on the left.

```robix
Int age = 12;
Int temperature = -5;
```

## Components

| Component | Meaning |
| --- | --- |
| `Int` | Whole-number type |
| `<name>` | Name created by the programmer |
| `=` | Assigns a value |
| `<whole-number>` | Integer without a decimal point |
| `-` | Indicates a negative number |

## Code example

Save this program as `Documentation/02WordsAndNumbers/Samples/Numbers.rx`:

```robix
Package WordsAndNumbers.Numbers;

Import Robix.Core;

Public Function Main() -> ExitCode {
    Int age = 12;
    Int temperature = -5;
    Print(age);
    Print(temperature);
    Return ExitCode.Success;
}
```

The complete sample is [Numbers.rx](./Samples/Numbers.rx).

## Output

Running the program prints:

```text
12
-5
```

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `Int age = 12;` creates a whole-number variable named `age`.
2. The value `12` is assigned to `age`.
3. `Int temperature = -5;` creates a variable for negative `-5`.
4. `Print(age)` prints `12`.
5. `Print(temperature)` prints `-5`.
6. `Return ExitCode.Success` finishes successfully.

## Whole-number forms

Robix source can write a whole number in more than one base:

| Form | Example | Meaning |
| --- | --- | --- |
| Decimal | `12` | Base 10 |
| Hexadecimal | `0x10` | Base 16 |
| Binary | `0b1010` | Base 2 |
| Octal | `0o14` | Base 8 |

Hexadecimal, binary, and octal forms are also whole numbers.

## Integer suffixes

A number may use a suffix to select a specific integer type:

| Suffix | Type |
| --- | --- |
| `i8` | `Int8` |
| `i16` | `Int16` |
| `i32` | `Int32` |
| `i64` | `Int64` |
| `u8` | `UInt8` |
| `u16` | `UInt16` |
| `u32` | `UInt32` |
| `u64` | `UInt64` |

For example, `255u8` has the `UInt8` type.

## Run the program

```text
Robix Documentation/02WordsAndNumbers/Samples/Numbers.rx
```

On Windows:

```text
Robix.exe Documentation\02WordsAndNumbers\Samples\Numbers.rx
```

## Important notes

- `12.5` is not a whole number.
- `-5` is a negative whole number.
- `Int` and integer suffix types have different ranges.
- A value outside the selected type range can cause a type or overflow diagnostic.
- Keyword `Int` and the programmer name `age` are different kinds of words.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| A decimal point appears in an `Int` value | The value is not an integer | Use a decimal or floating-point type described in later pages |
| An integer is too large | The selected type range is exceeded | Choose a larger type or suffix |
| The name is not found | The identifier has a different spelling | Use the exact declared name |

## Try this

1. Change `age` from `12` to `13`.
2. Change `temperature` from `-5` to `20`.
3. Change `12` to `0x0C` and run the program again.

## Related topics

- **Previous:** [Names](../01Start/Names.md)
- **Next:** [Words](./Words.md)
