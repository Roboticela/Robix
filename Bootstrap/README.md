# C++ bootstrap

The C++ seed is the recovery compiler. It reads Edition 1 source, checks syntax and mandatory semantics, and emits verified-source LLVM IR. The two public drivers call the same seed. The compiler driver verifies and lowers that IR for native builds, and the interpreter driver verifies it before execution.

Stage0 is the C++ recovery seed built from [Sources.json](Sources.json). It compiles the ordered Robix source bundle and links Stage1 against the [bootstrap host](Runtime/Host.c). Stage1 translates the complete Robix-written bootstrap compiler to C for Stage2. Stage2 translates the same compiler for Stage3. Clang lowers the generated C, and the [permanent LLVM binding](../Native/LLVM/Backend.c) emits native object files for the host linker. Stage2 and Stage3 must match at both the generated C and executable levels.

Each verified build is retained under `Generations/<sha256>/Stages` with separate `Stage0` through `Stage3` directories. `Hashes.json` records the source commit, exact build-input digest, producing compiler, target, optimization settings, and artifact hashes. `Reports/BootstrapEquivalence.json` records the Stage2 and Stage3 comparison. The build root continues to expose `Seed`, `Stage1`, `Stage2`, and `SelfHost` as development entry points. `ActiveGeneration.json` identifies the verified generation they came from.

Run `python -B Bootstrap/Build.py --BuildDir <directory> bootstrap-rollback <sha256>` to check and reactivate a retained generation. Both normal activation and rollback validate artifacts before publishing the active build manifest. Release staging packages the public drivers and their required support helpers. Generation executables and equivalence reports stay in the development build.

Robix-written compiler components stay in `Source` as their build stages advance. The C++ seed is retained as a recovery implementation. The native ABI and permanent platform adapters are described in [Native bindings](../Specifications/Architecture/NativeBindings.md).

The seed uses C++17, the standard library, and operating-system facilities. The [CMake target](CMakeLists.txt) builds Seed independently of the LLVM library. The full bootstrap additionally uses Clang, LLVM tools and headers, the LLVM C library, and the platform linker. Application frameworks and reusable language capabilities belong in separate projects or packages.

The [native toolchain policy](../Specifications/Architecture/NativeToolchain.md) records the selected LLVM version, supported bootstrap compilers, platform linkers, and release dependencies.

From the checkout root, build the seed and run its smoke test with CMake 3.20 or newer:

```text
cmake -S Bootstrap -B Build/SeedDebug -DCMAKE_BUILD_TYPE=Debug
cmake --build Build/SeedDebug --config Debug --target Seed
ctest --test-dir Build/SeedDebug -C Debug --output-on-failure
```

The supported configurations are Debug and Release. Single-configuration generators default to Release. Use a separate build directory for each single-configuration build. CMake and the full build keep object files and generated LLVM IR in build or scratch directories outside the source trees.

Build the complete recovery chain from source and verify its recorded artifacts:

```text
python -B Bootstrap/Build.py build
python -B Bootstrap/Tools/CheckArtifacts.py Build/Bootstrap
```

The artifact checker validates the output hashes and the Stage2/SelfHost fixed point. The [seed smoke test](Tests/SeedSmoke.py) checks valid input and verifies that invalid source produces no IR output.

Run `python -B Bootstrap/Build.py bootstrap-components` to inspect the [component inventory](Components.json). Each mapped component names an existing definition. Related responsibilities can share a directory or source file while their definitions remain distinct. The syntax tree is reserved for the parser and AST phase. Keep reservations in the inventory and add source files when they have code.

The [Robix toolchain architecture](../Specifications/Architecture/RobixToolchain.md) records the compiler and interpreter project entry points, their shared frontend, and the transition from the C++ seed.
