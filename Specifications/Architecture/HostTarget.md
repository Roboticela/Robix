# Host, target, and build platform

The host is the operating system and processor executing Robix or Robixc. Robix records the executable's process architecture separately so an emulated process does not silently select the host's native ABI. Windows queries the native machine through the operating system. Linux reports the kernel machine with `uname`. The native hosted tools currently require an x64 process on x64 Windows or Linux. [Windows native machine query](https://learn.microsoft.com/en-us/windows/win32/api/wow64apiset/nf-wow64apiset-iswow64process2)

The target is the platform for generated machine code. A registered target defines the operating system, processor architecture, instruction set, ABI, and native object format. The selected runtime is `Hosted` or `Freestanding`. The build profile identifies compilation settings, independently of the host and target. These values are reported by the `platforms` command and stay outside source-language syntax.

The build platform is the host and process that produced the bootstrap. New bootstrap and release manifests record it separately. Existing installations and build directories without that provenance report an unknown build platform.

Use `--Target` with a registered target name or compatible LLVM triple. With no explicit choice, native compilation uses the matching host. The managed `platforms --Target` command can inspect planned targets. The compiler rejects unsupported hosted targets before creating output. Retargeting a module's explicit LLVM triple or data layout requires a matching backend. The private object emitter refuses conflicts with its native ABI.

Managed commands report `Host001` for unsupported hosts or mismatched host toolchains, `Target001` for unknown target identities, and `Target002` for unsupported code generation. The public native compiler reports `Target002` when an explicit target is outside its supported backend. Explicit target assembly remains available through its separate toolchain path.
