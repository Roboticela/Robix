# Robix documentation

The constitution, language grammar, architecture decisions, and implementation contracts are development documentation. Start with the [Phase 1 constitution record](Phase1Acceptance.md), the [Edition 1 grammar](Specification/README.md), and the [repository architecture](../Specifications/Architecture/Repository.md). The [Phase 3 acceptance record](Phase3Acceptance.md) records architecture decisions and the Phase 4 handoff.

- [Bootstrap architecture](../Bootstrap/README.md)
- [Ownership](Specification/Ownership.md), [lifecycle](Specification/Lifecycle.md), and [memory growth](Specification/MemoryGrowth.md)
- [Project system](../Specifications/Architecture/ProjectTemplates.md) and [package system](../Specifications/Architecture/BuiltinPackages.md)
- [Diagnostics and verification](Specification/Verification.md)
- [Native ABI boundaries](../Specifications/Architecture/NativeBindings.md)

## End-user guides

The [installation guide](Guides/Installation.md) is approved for optional inclusion at release staging. The initial distribution keeps its Documentation directory empty. Use `distribute --IncludeDocumentation` to copy approved Markdown files from Documentation/Guides into a new release and include them in its file inventory.

Reserve Guides/Language, Guides/Packages, Guides/Commands, Guides/Assembly, and Guides/Bedrock for the language book, standard package API reference, compiler and interpreter commands, assembly, and freestanding development. Create content in these locations when it is ready for review. Keep release guides in Markdown. Contributor material uses Markdown, EBNF, and conventional test data formats in the development checkout.
