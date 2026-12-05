# Direct assembly execution

The `Robix.Assembly` tooling exposes `Robix Assembly`, which uses the same managed runner as `run-assembly` and the assembly form of `interpret`. Each requires `--TrustedAssembly`. The runner assembles and links an executable in a private temporary directory, validates the image, and starts a child process. The directory and image live until that process exits or is terminated. The operating-system loader owns the executable mappings and releases them when the process ends.

## Hosted native execution

The selected target must match the host operating system and CPU. Robix checks the host hardware and its own process architecture so that an emulated process cannot select native mode. The process loader establishes the initial stack and performs any architecture-specific instruction-cache synchronization for the mapped image. Robix never allocates an executable code buffer or changes a writable buffer into an executable one.

ELF load segments and PE sections must keep writable and executable memory apart. Robix checks the architecture, the entry address, and initialized executable storage. It also requires a non-executable ELF stack or PE compatibility with Windows Data Execution Prevention. These checks apply to the linked image before launch. [ELF program loading](https://refspecs.linuxfoundation.org/elf/elf.pdf#page=96) and [Microsoft PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format).

By default the host runtime calls `main` under the target ABI and turns its return value into a process exit status. `--EntryPoint` selects a raw executable entry and leaves initialization and termination to the assembly author. Raw entry code receives the operating system’s initial process state and must follow the target startup ABI. The debugger can inspect actual register values, nearby instructions and memory at entry or at a selected breakpoint. The run command supplies no custom register inputs and returns a process status. Code that needs to publish register values can explicitly write them to its output.

## Faults and emulators

Assembler errors retain the original source location. Robix identifies child-process signals on POSIX, where it returns `128 + signal`, and common Windows hardware faults, where it reports the NT status and returns 1. A positive `--Timeout` bounds the immediate child’s execution time. Privileged instructions remain subject to the host’s user-mode rules and can fault. The child still has the launching user’s privileges and may access files, the network, or other processes. Run only reviewed code.

`--Emulator` names an external executable. Each `--EmulatorArg` is passed as one argument, and the guest image is supplied last. Hosted guest images are checked against the selected target. Freestanding images must pass the freestanding linker checks and require an explicit emulator. The emulator owns guest memory, stack preparation, CPU state, instruction-cache behavior, and guest fault translation. Robix reports the emulator process’s own exit status or fault.
