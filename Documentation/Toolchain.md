# Robix toolchain and release contracts

## Installation

From a development checkout, run `python -B Bootstrap/Build.py build`, then `python -B Bootstrap/Build.py distribute <new-directory>`. The staging command checks the bootstrap content hashes, creates the installation in a temporary sibling directory, and publishes it after validation. Run `python -B Bootstrap/Build.py check-distribution <directory>` to check the layout and immutable release files again.

| Directory | Contents |
| --- | --- |
| `Bin` | `Robix` and `Robixc` executables. Windows adds `.exe`. |
| `Packages/Builtin` | Distributed standard package sources, manifests, documentation, and quality suites. |
| `Packages/Installed` | Mutable versioned package store. Immutable release verification excludes its contents. |
| `Shared` | Target-specific support IR, the release manifest, and the managed Python toolchain. |
| `Library` | Target-specific compiler helpers and the compiled Robix runtime archive. |
| `Documentation` | Reserved and empty in initial installations. Development documentation stays in the checkout. |

Use `Bin/Robix` to interpret `.rx` source and `Bin/Robixc` to compile or verify it. Run `python <install>/Shared/Toolchain/Build.py --help` for managed projects, tests, packages, and distribution verification. Hosted builds use the matching LLVM tools, linker, and system SDK from the host; these prerequisites are recorded in the distribution manifest. A staged installation can be moved without rebuilding.

Projects put ordinary outputs in their own `Build` directory. Default names include the selected target, such as `App-WindowsX64.exe` or `App-LinuxX64`. Explicit artifact names remain under the project author's control. The native formats are PE/COFF, `.lib`, and `.dll` on Windows and ELF, `.a`, and `.so` on Linux. Freestanding raw images use `.bin`.

## Compatibility and availability

`Build.py capabilities` reports the host ABI, supported and planned targets, package availability, and reserved file roles. The release manifest records the layout version, language edition, runtime ABI version, LLVM version, and target triple. A `Toolchain` manifest can require `LanguageEdition`, `RuntimeAbi`, and `LLVMVersion`. The current language edition and Robix runtime ABI are both `1`.

Language changes that break existing source require a new edition. Native layout, calling convention, exported runtime symbol, or ownership changes that break binary consumers require a new runtime ABI version. Rebuild native consumers against the new ABI. The operating-system ABI and Robix runtime ABI are tracked separately. Versioned packages use numeric `major.minor.patch` and support exact or compatible caret requirements. Restores pin exact versions and content hashes inside `.rxp`. Published versions are immutable. Signed repositories additionally validate the package signature.

Windows X64 and Linux X64 are the initial native targets. Hosted ARM64 targets are planned. `.rxu`, `.rx3d`, and catalog entries marked `Reserved` identify future functionality. The bootstrap uses the existing C/C++ host and external LLVM tools so it can be rebuilt from source while the self-hosted toolchain grows. The installed `Documentation` directory stays empty to preserve the initial layout. These are tracked architectural decisions. Record the reason, scope, and impact of any future deviation alongside the affected contract.

## Verification and performance

Run `python -B Bootstrap/Build.py verify --Report Build/Reports/Verification.json` for release and change verification. The suite compares independent bootstrap builds byte for byte, tests relocation, and includes positive, negative, native/interpreter, memory, and resource regressions. Each run also records the C and Robix medians and matching checksum for the same scalar workload. Compare timing samples from similar hosts and toolchain versions. Timing measurements are expected to vary.

Project artifact, test execution, and static verification caches key results on content and the settings and toolchain that produced them. Actual imports are checked for test and verification cache reuse. Static verification results have separate entries from test executions. `--NoCache` reruns the selected operation, and performance tests run fresh. Build cache data is disposable. Initial release files contain relative paths and sorted content hashes rather than build dates.

Public APIs and architectural contracts require documentation of inputs, behavior, effects, compatibility, and limitations. Tests for new language behavior include a successful case and a rejected or failing case. Memory and resource changes require a regression in the verification suite. Standard package metadata must link to its API documentation, tests, memory checks, and benchmarks. See [Security reporting](../SECURITY.md) for the security maintenance policy.
