# Math

**CHAPTER 02 — WORDS AND NUMBERS**

## Read this first

- [Numbers](./Numbers.md)
- [Variables](./Variables.md)

## Overview

Robix arithmetic expressions use symbols for common operations. Integers can be added, subtracted, multiplied, divided, and divided to find a remainder.

## Definition

An arithmetic expression calculates a number from values and operators.

| Operator | Operation | Example |
| --- | --- | --- |
| `+` | Addition | `10 + 3` |
| `-` | Subtraction | `10 - 3` |
| `*` | Multiplication | `10 * 3` |
| `/` | Division | `10 / 3` |
| `%` | Remainder | `10 % 3` |

## Syntax

```robix
<left> + <right>
<left> - <right>
<left> * <right>
<left> / <right>
<left> % <right>
```

Robix evaluates multiplication, division, and remainder before addition and subtraction.

## Components

| Component | Meaning |
| --- | --- |
| `+` | Adds two values |
| `-` | Subtracts the right value |
| `*` | Multiplies two values |
| `/` | Divides one value by another |
| `%` | Returns the remainder |
| `()` | Groups part of an expression |

## Code example

Save this program as `Documentation/02WordsAndNumbers/Samples/Math.rx`:

```robix
Package WordsAndNumbers.Math;

Import Robix.Core;

Public Function Main() -> ExitCode {
    Int left = 10;
    Int right = 3;

    Print(left + right);
    Print(left - right);
    Print(left * right);
    Print(left / right);
    Print(left % right);
    Return ExitCode.Success;
}
```

The complete sample is [Math.rx](./Samples/Math.rx).

## Output

Running the program prints:

```text
13
7
30
3
1
```

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `left + right` adds `10` and `3`.
2. `left - right` subtracts `3` from `10`.
3. `left * right` multiplies `10` and `3`.
4. `left / right` divides `10` by `3`.
5. `left % right` finds the remainder after division.
6. `Return ExitCode.Success` finishes successfully.

## Whole-number division

When both values are whole numbers, division keeps the whole-number result. It does not keep a fraction.

```robix
Print(10 / 3);
```

The result is `3`, not `3.333`.

Use a floating-point type to keep a decimal result.

## Operator order

Robix follows normal arithmetic order:

```robix
Print(2 + 3 * 4);
```

The result is `14` because `3 * 4` is calculated first.

Use parentheses to make the order clear:

```robix
Print((2 + 3) * 4);
```

The result is `20`.

## Run the program

```text
Robix Documentation/02WordsAndNumbers/Samples/Math.rx
```

On Windows:

```text
Robix.exe Documentation\02WordsAndNumbers\Samples\Math.rx
```

## Important notes

- Multiplication, division, and remainder are ranked above addition and subtraction.
- Parentheses control which operation happens first.
- Integer division drops the fraction.
- Division by zero is an error.
- The remainder uses the value of the integer division pair.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| Division gives `3` instead of `3.333` | Both values are integers | Use a floating-point type |
| Division by zero occurs | The right value is `0` | Check the divisor before dividing |
| The wrong result is calculated | Operators were evaluated in the default order | Add parentheses |

## Try this

1. Change `left` from `10` to `20`.
2. Change `right` from `3` to `5`.
3. Add parentheses around `left - right` and predict the result.

## Related topics

- **Previous:** [Variables](./Variables.md)
- **Next:** [True and False](./TrueAndFalse.md)
