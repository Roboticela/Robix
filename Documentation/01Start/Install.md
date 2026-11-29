# Installation

**CHAPTER 01 — GETTING STARTED**

## Overview

The Robix toolchain is distributed as an archive containing the interpreter, compiler, built-in packages, runtime files, and supporting tools.

Installation is complete when `Robix` and `Robixc` can be found and return help text.

## Definition

The `Bin` folder contains the command-line tools:

- `Robix` is the interpreter.
- `Robixc` is the compiler.
- `Robix.exe` and `Robixc.exe` are the Windows executable names.

## Supported archives

Choose the archive that matches the operating system and processor.

| Platform | Archive name |
| --- | --- |
| Linux x64 | `robix-linux-x64.zip` |
| Linux ARM64 | `robix-linux-arm64.zip` |
| Linux ARM | `robix-linux-arm.zip` |
| Linux RISC-V64 | `robix-linux-riscv64.zip` |
| Linux PPC64LE | `robix-linux-ppc64le.zip` |
| Linux S390X | `robix-linux-s390x.zip` |
| Linux LoongArch64 | `robix-linux-loongarch64.zip` |
| Windows x64 | `robix-windows-x64.zip` |
| Windows ARM64 | `robix-windows-arm64.zip` |
| Windows x86 | `robix-windows-x86.zip` |

## Tool paths

After extraction, the tools are located in `Bin`.

| Platform | Interpreter path | Compiler path |
| --- | --- | --- |
| Linux | `Bin/Robix` | `Bin/Robixc` |
| Windows | `Bin\Robix.exe` | `Bin\Robixc.exe` |

## Linux

### Syntax

```bash
./Bin/Robix <command>
./Bin/Robixc <command>
```

### Installation steps

Extract the archive and enter the Robix folder:

```bash
unzip robix-linux-x64.zip
cd Robix
```

Run the tools by path:

```bash
./Bin/Robix Help
./Bin/Robixc Help
```

### Optional `PATH` setup

Add `Bin` to `PATH` when the commands are not found by name:

```bash
export PATH="$PWD/Bin:$PATH"
```

### Verification

```bash
Robix Help
Robixc Help
```

Both commands must print help information.

## Windows

### Syntax

```powershell
.\Bin\Robix.exe <command>
.\Bin\Robixc.exe <command>
```

### Installation steps

Extract the matching Windows archive. Open PowerShell in the Robix folder and test the tools using their full names:

```powershell
.\Bin\Robix.exe Help
.\Bin\Robixc.exe Help
```

### Optional `PATH` setup

Add `Bin` to `PATH` for the current PowerShell session:

```powershell
$env:Path = "$PWD\Bin;" + $env:Path
```

### Verification

```powershell
Robix.exe Help
Robixc.exe Help
```

Both commands must print help information.

## Components

| Folder or file | Purpose |
| --- | --- |
| `Bin/` | Interpreter and compiler executables |
| `Packages/Builtin/` | Built-in Robix packages |
| `Packages/Installed/` | Additional installed packages |
| `Shared/` | Operating-system support files |
| `Library/` | Compiler and runtime units |
| `Documentation/` | Language documentation |

## Important notes

- On Linux, use `Robix` and `Robixc`.
- On Windows, use `Robix.exe` and `Robixc.exe`.
- Add `Bin` to `PATH` only if the command name is not found.
- A Linux `PATH` change affects the current shell.
- A Windows PowerShell `PATH` change affects the current session.
- `Robixc` does not compile `.test.rx` or `.tests.rx` test files.

## Related topics

- **Previous:** [Welcome](./Welcome.md)
- **Next:** [Hello Program](./Hello.md)
