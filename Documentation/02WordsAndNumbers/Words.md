# Words

**CHAPTER 02 — WORDS AND NUMBERS**

## Read this first

- [Numbers](./Numbers.md)
- [Welcome](../01Start/Welcome.md)
- [Run a Robix Program](../01Start/Run.md)

## Overview

Text is a sequence of characters enclosed in double quotes. In Robix, text is stored with the `String` type.

Examples include `"Hello"`, `"Maya"`, `"Robix"`, and `"The score is 5"`.

## Definition

`String` is the name of the text type. A `String` value can be stored, printed, joined, compared, or passed to a function.

## Syntax

```robix
String <name> = "<text>";
```

The quotes belong to the text. They are not printed.

## Components

| Component | Meaning |
| --- | --- |
| `String` | Text type |
| `<name>` | Name created by the programmer |
| `=` | Assigns a value |
| `"..."` | Ordinary text |
| `\n` | New line inside text |

## Code example

Save this program as `Documentation/02WordsAndNumbers/Samples/Words.rx`:

```robix
Package WordsAndNumbers.Words;

Import Robix.Core;

Public Function Main() -> ExitCode {
    String greeting = "Hello";
    String name = "Maya";
    Print(greeting);
    Print(name);
    Return ExitCode.Success;
}
```

The complete sample is [Words.rx](./Samples/Words.rx).

## Output

Running the program prints:

```text
Hello
Maya
```

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `String greeting = "Hello";` creates text named `greeting`.
2. `String name = "Maya";` creates text named `name`.
3. `Print(greeting)` prints `Hello`.
4. `Print(name)` prints `Maya`.
5. `Return ExitCode.Success` finishes successfully.

## Text with a new line

The `\n` escape adds a new line inside text:

```robix
Print("First line\nSecond line");
```

Output:

```text
First line
Second line
```

## Character text

Robix also has `Char` for a single character:

```robix
Char letter = 'A';
```

Single quotes contain a character. Double quotes contain a `String`.

## Run the program

```text
Robix Documentation/02WordsAndNumbers/Samples/Words.rx
```

On Windows:

```text
Robix.exe Documentation\02WordsAndNumbers\Samples\Words.rx
```

## Important notes

- Ordinary text uses double quotes.
- A character uses single quotes.
- Text does not become a number just because it contains digits.
- `"\n"` creates a new line; it does not print the letters backslash and n.
- Keep opening and closing quotes balanced.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| Text is not closed | A closing `"` is missing | Add the closing double quote |
| `String` is assigned a number | `"12"` is text; `12` is a number | Use quotes only for text |
| `Char` is given several characters | `Char` holds one character | Use `String` for multiple characters |

## Try this

1. Change `Maya` to another name.
2. Change `Hello` to `Welcome`.
3. Print `"Hello\nMaya"` and predict two lines.

## Related topics

- **Previous:** [Numbers](./Numbers.md)
- **Next:** [Variables](./Variables.md)
