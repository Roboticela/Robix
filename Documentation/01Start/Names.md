# Names

**CHAPTER 01 — GETTING STARTED**

## Read this first

- [Welcome](./Welcome.md)
- [Installation](./Install.md)
- [Your First Robix Program](./Hello.md)
- [Run a Robix Program](./Run.md)
- [Comments](./Comments.md)

## Overview

Robix separates language words from names created by the programmer:

- Keywords use PascalCase.
- Variables and parameters use camelCase.
- Functions, types, and classes use PascalCase.
- Constants use UPPER_SNAKE_CASE.

## Definition

A keyword is a word reserved by the Robix language.

An identifier is a name that the programmer creates for a variable, parameter, function, type, package, or constant.

## Syntax

```robix
Public Function SayHello() -> ExitCode {
    Return ExitCode.Success;
}
```

Keywords use this PascalCase form:

```text
Function
Public
Return
String
Int
```

Robix naming conventions keep the purpose visible:

```text
studentName
SayHello
MAX_ATTEMPTS
```

`studentName` is camelCase, `SayHello` is PascalCase, and `MAX_ATTEMPTS` is UPPER_SNAKE_CASE.

## Components

| Component | Meaning |
| --- | --- |
| `Function` | PascalCase keyword |
| `Public` | PascalCase keyword |
| `SayHello` | PascalCase function name |
| `studentName` | camelCase variable name |
| `MAX_ATTEMPTS` | UPPER_SNAKE_CASE constant name |
| PascalCase | Each word starts with a capital letter |
| camelCase | The first word is lower-case; later words start with capitals |
| UPPER_SNAKE_CASE | Every letter is upper-case; words use `_` |

## Code example

Save this program as `Documentation/01Start/Samples/Names.rx`:

```robix
Package Robotics.Names;

Import Robix.Core;

Public Function Main() -> ExitCode {
    String studentName = "Maya";
    Print(studentName);
    Return ExitCode.Success;
}
```

The complete sample is [Names.rx](./Samples/Names.rx).

## Output

Running the program prints:

```text
Maya
```

The final status is:

```text
Exit 0  Success  Program completed successfully.
```

## Explanation

1. `String` is a language keyword. It describes text.
2. `studentName` is a camelCase variable name.
3. `String studentName = "Maya";` creates a text value.
4. `Print(studentName)` prints the value stored under that exact identifier.
5. `Return ExitCode.Success` finishes `Main` successfully.

## Keyword rules

Robix keywords use PascalCase:

| Correct | Incorrect |
| --- | --- |
| `Function` | `function` |
| `Public` | `public` |
| `Return` | `return` |
| `String` | `string` |
| `Int` | `int` |

Use the complete, correctly spelled keyword.

## Identifier rules

An identifier can use a name chosen by the programmer. Follow the convention for that kind of name and keep its declared spelling everywhere.

This variable name:

```text
studentName
```

must not be written with this variable style:

```text
studentname
StudentName
student_name
```

If the name refers to a function or type, use PascalCase. If it refers to a constant, use UPPER_SNAKE_CASE.

## Run the program

```text
Robix Documentation/01Start/Samples/Names.rx
```

On Windows:

```text
Robix.exe Documentation\01Start\Samples\Names.rx
```

## Important notes

- Keywords are reserved words.
- Keywords use PascalCase.
- Programmer names are case-sensitive and keep their written spelling.
- A declaration and every use must refer to the same identifier.
- Package and function names are identifiers too.

## What can go wrong

| Problem | Meaning | Fix |
| --- | --- | --- |
| An identifier is not found | The name is spelled differently from its declaration | Use the declared spelling and naming style |
| A keyword is underlined or rejected | The lowercase form was used | Use the PascalCase keyword |
| `StudentName` and `studentName` look almost the same | They may belong to different naming roles | Use PascalCase for types/functions and camelCase for variables |

## Try this

1. Change `Maya` to another name.
2. Change `studentName` to `pupilName` everywhere.
3. Change `String` to lowercase only for a warning and restore the correct spelling.

## Related topics

- **Previous:** [Comments](./Comments.md)
- **Next:** [Numbers](../02WordsAndNumbers/Numbers.md)
