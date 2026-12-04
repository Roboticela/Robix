# Robix installation

The installed root contains `Bin`, `Packages`, `Shared`, `Library`, and `Documentation`. `Bin` holds the public compiler and interpreter. `Packages/Builtin` holds the official packages that ship with the release. `Packages/Installed` starts empty and holds user-installed versions. `Shared` holds the release inventory, host support, native dependency notices, and managed command modules. `Library` holds the native runtime and private tools. The initial release creates an empty `Documentation` directory.

Move the installation as one directory. The tools resolve the installed components from the executable or managed command location, including when invoked from another working directory. Add the relocated `Bin` path to the user's `PATH` to invoke the tools by name.

The host runtime, private helpers, and built-in package catalog are required. Additional target support and native executables reserved for future releases are optional unless listed as installed in the release inventory. Development compiler sources, C++ bootstrap sources, and repository verification scripts are available in the source checkout.

`Library/<host>` contains the native language seed used for shared verification, the LLVM object emitter used by compiler infrastructure, and the target-qualified native runtime archive. The interpreter locates its runtime IR in `Shared/<host>`, alongside the host identity and out of the package search path. `Packages/Builtin` provides the official package sources and package-native assets declared by their own manifests. `Packages/Installed` contains user-installed versions. The release checker enforces the exact private native inventory, including the host directory.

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

## Install and maintain a release

Run installation maintenance from the checkout. The installer defaults to `%LOCALAPPDATA%\Robix` on Windows and `$XDG_DATA_HOME/Robix` on Linux, falling back to `~/.local/share/Robix` on Linux. Pass `--System` to select `%ProgramFiles%\Robix` or `/opt/Robix`, or use `--Root <path>` to select a dedicated directory. System installation requires write permission on the installation directory and its parent. Package writes for that installation require write permission on `Packages/Installed`.

- Run `python -B Bootstrap/Build.py install-toolchain <staged-release>` to install.
- Run `python -B Bootstrap/Build.py toolchain-path` to print the selected `Bin` directory. Add it to your user PATH, or to the system PATH when administering a system installation. Maintenance commands leave PATH edits to the shell or administrator.
- Close open Robix tools before maintenance. Run `install-toolchain <staged-release> --Update` to stage and verify a replacement before switching the installation directory. The operation keeps `Packages/Installed` and rejects incompatible built-in package versions. Keep working projects in directories outside the installation root.
- Run `check-distribution <installation-root>` to verify the installation. Use `install-toolchain <original-staged-release> --Repair` to restore missing or damaged managed files while preserving installed packages. Repair requires the installation's readable release inventory.
- Run `uninstall-toolchain` to remove the managed tools. The package store stays at the same path when it has content. A subsequent install reuses it. Use `uninstall-toolchain --RemovePackages` when you also want to remove the store. Maintenance refuses linked installation paths and unrelated entries outside the package store.
