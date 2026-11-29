# Commands, Flags, Targets, Exit Codes, and Build Names

Taken from `Robix.rx` and `Robixc.rx`. Each box is one section.

## Robix commands

- [ ] `Robix Help`
- [ ] `Robix Version`
- [ ] `Robix Run`
- [ ] `Robix Test`
- [ ] `Robix Debug`
- [ ] `Robix Config`
- [ ] `Robix New`
- [ ] `Robix Init`
- [ ] `Robix Open`
- [ ] `Robix Structure`
- [ ] `Robix Validate`
- [ ] `Robix Tasks`
- [ ] `Robix Doctor`
- [ ] `Robix Environment`
- [ ] `Robix Completion`
- [ ] `Robix Install`
- [ ] `Robix Remove`
- [ ] `Robix Update`
- [ ] `Robix List`
- [ ] `Robix Search`
- [ ] `Robix Outdated`
- [ ] `Robix Verify`
- [ ] `Robix Lock`
- [ ] `Robix Cache`
- [ ] `Robix Format`
- [ ] `Robix Lint`
- [ ] `Robix Explain`
- [ ] `Robix Diagnose`
- [ ] `Robix Graph`
- [ ] `Robix Modules`
- [ ] `Robix Watch`
- [ ] `Robix Profile`
- [ ] `Robix Check`
- [ ] `Robix Info`
- [ ] `Robix Clean`
- [ ] `Robix Restore`
- [ ] `Robix Self`
- [ ] `Robix Pack`
- [ ] `Robix Publish`
- [ ] `Robix Build`

## Robix flags

- [ ] `--breakat`
- [ ] `--class`
- [ ] `--configuration`
- [ ] `--console=off`
- [ ] `--console=on`
- [ ] `--continue`
- [ ] `--coverage`
- [ ] `--dependencies`
- [ ] `--dryrun`
- [ ] `--failed`
- [ ] `--file`
- [ ] `--filter`
- [ ] `--force`
- [ ] `--function`
- [ ] `--global`
- [ ] `-h`
- [ ] `--help`
- [ ] `--imports`
- [ ] `--nocache`
- [ ] `--nocolor`
- [ ] `--output`
- [ ] `--parallel`
- [ ] `--profile`
- [ ] `--quiet`
- [ ] `--report`
- [ ] `--sequential`
- [ ] `--stack`
- [ ] `--step`
- [ ] `--stop`
- [ ] `--stoponfailure`
- [ ] `--target`
- [ ] `--trace`
- [ ] `--updatesnapshots`
- [ ] `-v`
- [ ] `--variables`
- [ ] `--verbose`
- [ ] `--version`
- [ ] `--watch`

## Robixc commands

- [ ] `Robixc Help`
- [ ] `Robixc Version`
- [ ] `Robixc Targets`
- [ ] `Robixc Doctor`
- [ ] `Robixc Cache`
- [ ] `Robixc Toolchain`
- [ ] `Robixc Link`
- [ ] `Robixc Disassemble`
- [ ] `Robixc Symbols`
- [ ] `Robixc Dependencies`
- [ ] `Robixc Explain`
- [ ] `Robixc Report`
- [ ] `Robixc Info`
- [ ] `Robixc Clean`
- [ ] `Robixc Rebuild`
- [ ] `Robixc Check`
- [ ] `Robixc Analyze`
- [ ] `Robixc Build`
- [ ] `Robixc Compile`
- [ ] `Robixc File.rx` — compile that file
- [ ] `Robixc Compile File.rx` — same compile
- [ ] A `.rxp` path, `Build`, `Compile Build`, and `Compile project.rxp` compile the project
- [ ] `Robixc File.test.rx` and `File.tests.rx` are rejected

## Robixc flags

- [ ] `--analyze`
- [ ] `--asm`
- [ ] `--clean`
- [ ] `--debug`
- [ ] `-h`
- [ ] `--help`
- [ ] `--ir`
- [ ] `--nocache`
- [ ] `--nooptimize`
- [ ] `--nosymbols`
- [ ] `--optimize`
- [ ] `--output`
- [ ] `--parallel`
- [ ] `--profile`
- [ ] `--rebuild`
- [ ] `--release`
- [ ] `--skiptests`
- [ ] `--stats`
- [ ] `--symbols`
- [ ] `--target`
- [ ] `-v`
- [ ] `--verbose`
- [ ] `--version`

## Targets

- [ ] `WindowsX64`
- [ ] `WindowsARM64`
- [ ] `LinuxX64`
- [ ] `LinuxARM64`
- [ ] The default target is the host. This machine uses `WindowsX64` when that is the host.

## Exit codes

- [ ] `Success` — 0
- [ ] `WarningExecution` — 1
- [ ] `ErrorExecution` — 2
- [ ] `InvalidArguments` — 3
- [ ] `Custom` — 4, or the number the program chooses when `Custom` carries a code

## Build names

- [ ] `Build/<Stem>/<Target>/<Stem>.exe` on Windows
- [ ] `Build/<Stem>/<Target>/<Stem>` on Linux
- [ ] Imported package `.dll` on Windows and `.o` on Linux, in that same folder
- [ ] `Build/Cache/CompileStats.txt`
- [ ] `Build/Cache/BuildReport.txt`
- [ ] `Build/Cache/Last.txt`
- [ ] `Build/Cache/Coverage.txt`
- [ ] `Build/Cache/TestReport.txt`
- [ ] `Build/Cache/TestsCache.txt`
- [ ] `Build/Cache/Config.txt`
- [ ] `Build/Cache/Snapshots`
- [ ] `Build/Cache/Packages`
- [ ] `Build/Cache/<token>Hash.txt`
- [ ] `Build/Cache/<token>Tests.txt`
- [ ] `Build/Cache/<token>Link.txt`
- [ ] `Build/Cache/<token>Record.txt`
- [ ] `Build/Cache/<token>Symbols.txt`
- [ ] Listing `<output>.rxasm` beside the program
