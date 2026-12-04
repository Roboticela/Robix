# Robix installation

The installed root contains `Bin`, `Packages`, `Shared`, `Library`, and `Documentation`. `Bin` holds the public compiler and interpreter. `Packages/Builtin` holds the official packages that ship with the release. `Packages/Installed` starts empty and holds user-installed versions. `Shared` holds the release inventory, host support, native dependency notices, and managed command modules. `Library` holds the native runtime and private tools. The initial release creates an empty `Documentation` directory.

Move the installation as one directory. The tools resolve the installed components from the executable or managed command location, including when invoked from another working directory. Add the relocated `Bin` path to the user's `PATH` to invoke the tools by name.

The host runtime, private helpers, and built-in package catalog are required. Additional target support and native executables reserved for future releases are optional unless listed as installed in the release inventory. Development compiler sources, C++ bootstrap sources, and repository verification scripts are available in the source checkout.

Linux uses executable ELF files named `Robix` and `Robixc`, with execute permission for the user. Windows uses native PE files named `Robix.exe` and `Robixc.exe`. Keep the host architecture, runtime, and private executables from the same build together. The Windows C runtime and matching LLVM tools must be available on the host. When LLVM supplies `LLVM-C.dll`, make it available to the native object emitter. The optional `Assembler` name is reserved for a native tool.

`Shared/Toolchain.id` identifies the layout, release, language edition, runtime ABI, target, and LLVM build. Native startup checks it and the host runtime before dispatching the requested operation. The distribution checker also inspects executable formats, architecture, and role identity without running the files.

`Shared/Targets.json` describes each Windows and Linux target separately for X64 and ARM64. The installed host directory includes runtime IR and a target identity, and its runtime archive lives in `Library/<target>`. The target registry reserves distinct areas for startup objects, linker support, system libraries, and native bindings. Cross-target registry entries are optional for a host-only release and carry their availability explicitly. `distribute --Minimal` omits reserved cross-target directories.

Windows SDK and MSVC libraries and Linux sysroots are external inputs. Select them in the project toolchain settings when needed. SDK paths must supply the requested architecture's import libraries. A Linux sysroot's startup objects must match the declared architecture when present. Release staging uses an explicit file inventory and excludes third-party SDK payloads.

`Shared/LLVM/Dependencies.json` records the required external LLVM tools, native library provider, version, and attribution. LLVM is provided by the LLVM Project under Apache-2.0 with LLVM exceptions. [LLVM Project license](https://llvm.org/LICENSE.txt)

## Build and stage a release

1. Check out the recorded source revision and use the LLVM version and host toolchain required by the build.
2. Run `python -B Bootstrap/Build.py build --Channel Production`. Use `Prerelease` for a prerelease or omit the option for the descriptor's development channel.
3. Run `python -B Bootstrap/Build.py distribute`. The default output is `Build/Release/<host>/<version>-<channel>`. Use an explicit destination for separate verification runs.
4. Run `python -B Bootstrap/Build.py check-distribution <path>` to inspect the staged release. Its inventory records the native dynamic dependencies and hashes of the immutable installation files.

Run the build and staging on each supported host for separate Windows x64 and Linux x64 releases. `--CrossTarget <target>` includes the corresponding toolchain reference and any declared package libraries for that target. Host-specific SDKs still come from the platform provider. The staging process validates the public tools' reported versions and compiles and interprets a small program before publishing the directory. It uses verified package snapshots to derive target-specific manifests.
