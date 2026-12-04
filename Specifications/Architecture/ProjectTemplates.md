# Project templates

`Robix New Name` creates a Console application in a directory under the current directory. Use `Robix New .` in an empty directory. The manifest takes its name from that directory, or from `--Name` when supplied. Running `Robix New` without a destination prompts for a name. The generator checks that the destination is empty before writing. `Robix New --Templates` lists the template layouts and their availability.

Console projects start with `Name.rxp`, `Source/Main.rx`, and `Tests/Main.test.rx`. The manifest selects the entry, source and test discovery roots, and hosted runtime. The starter uses the bundled `Robix.Core` exit status. `--NoTests` omits the example suite. `--Assets` and `--Tools` opt into their corresponding directories. Network and Window layouts are reserved, and the `.rxu` frontend is deferred.

`--Category Canvas` starts with only the manifest and `Main.rx`. The manifest discovers sibling source files and has no initial package dependencies. Move files into additional directories and update the manifest when the project grows.

`SourceDirectory` discovers ordinary `.rx` files and `TestDirectory` discovers `.test.rx` files. Both settings accept repeated declarations. Discovery skips linked paths, hidden paths, build output, package stores, and nested manifests. Source discovery skips the declared test, assets, and tools directories. Explicit `Source` and `Test` fields remain available. A standalone file or explicitly selected test directory works without a manifest. Dependency declarations and resolution records stay in `.rxp`.

## Bedrock

Use `--Category Bedrock --Kind Kernel` or `--Category Bedrock --Kind Firmware` for a minimal freestanding project. On supported hosts each starter builds a native image and a raw `.bin` under [the target output directory](BuildLayout.md). The starter has no hosted imports and explicitly selects `Allocator = "None"`. It provides an entry symbol for build verification. Integrating an image with hardware or a bootloader requires platform-specific startup and image configuration.

Every Bedrock scaffold reserves `Source/Hardware` and `Native/Startup`, `Native/Assembly`, `Native/Linker`, and `Native/Runtime`. Use target-specific subdirectories of `Native/Runtime` when supplying your own objects. Configure the entry symbol, native link objects, Linux linker script, and optional external allocator in the manifest. Custom allocators use the language's `Allocator` declaration with `Allocator = "External"` in the manifest.

OS, BIOS, Driver, and Bootloader are reserved scaffolds. Their manifests carry `TemplateStatus = "Reserved"` and reject builds until the author supplies the platform configuration and removes that status.
