# Assembly integration

Robix assembles `.s` and `.asm` files only with `--TrustedAssembly`. Both extensions use the selected dialect. `--Target` selects the LLVM architecture, ABI and object format. Omit it to use the native Clang target.

| Dialect | Assembler | Source syntax |
| --- | --- | --- |
| `Gnu` | Clang's integrated assembler | X64 AT&T by default, X64 Intel after `.intel_syntax noprefix`, and GNU AArch64 on ARM64 |
| `Masm` | LLVM's separate `llvm-ml` tool on PATH | Microsoft assembly for x86 Windows targets |

The assembler reports errors against the original file and keeps its line and column diagnostics. Robix verifies registered target object formats before placing an artifact at its destination. Use `disassemble` to inspect the generated instructions with `llvm-objdump`. X64 listings can select `--Dialect Att` or `--Dialect Intel`.

## Checked inline assembly

Inline `Asm` requires `Permit Hardware` and an unsafe context. It uses a bounded, fall-through X64 AT&T instruction subset. ARM64 code can use a standalone assembly unit. Every inline operation is emitted as volatile LLVM assembly and retains the compiler-managed stack and calling convention.

- The constraint list puts an optional `=r` or early-clobber `=&r` result first, then inputs, then clobbers. An expression produces one `Int32` result. A statement has zero results.
- Inputs accept `r` for an `Int32` or a pointer with a memory contract, `i` for a compile-time `Int32`, and `0` for an `Int32` tied to result zero. Templates refer to operands as `$0`, `$1`, and so on. Use `$$` before a literal immediate.
- Literal general-purpose registers require an explicit clobber, and instructions that change flags require `~{cc}`. Robix reserves stack, frame and privileged registers. Inline assembly excludes labels, directives, branches and calls.
- The memory contract is `NoMemory`, `ReadMemory`, `WriteMemory` or `ReadWriteMemory`. A memory contract beyond `NoMemory` requires `~{memory}`. A checked memory operand uses a base register or operand with an optional constant displacement.
- Inline assembly uses `NoOwnership`. An external assembly function can declare reviewed memory and ownership effects with `AssemblyContract` on an `Unsafe Extern` declaration.

`Asm Function` accepts `Int32` parameters and an `Int32` or `Void` result. The function body is a single checked `Asm` operation. Call it through `Unsafe`. Custom prologues, custom epilogues and naked functions belong in standalone assembly where the author supplies the frame and platform ABI contract.

The compiler and interpreter share the inline verifier. LLVM checks the encodings during native emission. A successful build does not prove that native assembly honors its declared effects, preserves the calling convention or accesses valid memory. Review standalone assembly and its linked dependencies before granting trust.
