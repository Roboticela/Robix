Equal to all four means four different runtimes. The grammar already has most of the words. The work is making those words compile, then adding the pieces those languages run that Robix still skips.

Do these in order. Later items depend on the encoder.

## 1. Finish the compiler you already started

The assembler writes `; skip` for any opcode it does not know, and imported packages such as `Robix.Core` stop at "Not encoded yet." Until that is gone, new syntax will not show up in a native binary.

- Encode every opcode the lowerer emits: calls, fields, classes, `Match`, `Try`, `Await`, `Yield`, closures, and generics.
- Link every built-in package as a real `.dll` or `.o`, including `Robix.Core`.
- Parse `Cast`. The tree has that kind, and the parser never builds it.
- Encode `LinuxARM64` and `WindowsARM64`. They are named and not encoded.
- One calling convention so a Robix function can call C and be called from C.

## 2. To stand with C

- Pointers, addresses, and sized integers (`i8` through `i64`, `u8` through `u64`) that survive compilation.
- A C struct layout: field order, alignment, and padding a C header would use.
- `malloc` and `free`, or the `Robix.Memory` package, encoded and callable.
- Function pointers and variadic `Extern` functions.
- Unions, bit fields, and a fixed-size array whose length is part of the type.
- Link `kernel32` on Windows and the C library on Linux, and call them through `Extern`.

## 3. To stand with C++

- Monomorphize generics so `List<Int>` and `List<String>` become real native types.
- Constructors and destructors that run, including `Base` calls, so an object can own a resource and release it.
- A vtable for `Virtual`, `Override`, `Abstract`, `Interface`, and `Trait`.
- `Try`, `Catch`, and `Throw` that unwind native frames.
- Lambdas and operator overloads that encode.
- `Consteval` that actually evaluates at compile time.
- The collection and algorithm packages compiled, not only present as source: list, string, map, sort, and search.