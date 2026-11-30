# File Kinds

Every file kind the language names, and every word those files use.

## Kinds

- [ ] `.rx` — A Robix program or library. Parsed by `Parser.rx`.
- [ ] `.test.rx` — A companion test file. `Robix Test` runs it. `Robixc` rejects it.
- [ ] `.tests.rx` — The other companion test suffix. Same rule as `.test.rx`.
- [ ] `.rxp` — A project file. Parsed by `ProjectSystem.rx`.
- [ ] `.rxu` — A user-interface document. This folder has the editor grammar and no `UI/*.rx` parser. The grammar colors tags, `<!-- -->` notes, and `{ }` expressions. The page does not invent element names.
- [ ] `.rx3d` — Named as a 3D scene in `README.md` and the editor. The editor grammar colors `Scene`, `Node`, `Mesh`, `Camera`, `Light`, `Material`, `Cube`, `Sphere`, and `Transform`, plus tags, `//` notes, `<!-- -->` notes, numbers, strings, and `{ }` expressions. No compiler parser for `.rx3d` was found. The page says that and does not invent a scene program.
- [ ] `.rxasm` — The assembly listing `Robixc` writes beside the program, under `Build`.
- [ ] `.robixignore` — A user ignore file. It stays in the project. It is not a generated folder.

## Project file words

The project parser accepts a name, a string, a list, a named block, a call, a property, `If`, `Function`, `Const`, and `Let`. Named blocks include `Executable`, `File`, `Group`, `Package`, and `Task`. See `Documentation/07Projects/ProjectFile.md` for the supported `.rxp` behavior and deferred features.

- [ ] `Project`
- [ ] `Type`
- [ ] `Version`
- [ ] `Description`
- [ ] `Source`
- [ ] `Defaults`
- [ ] `Target`
- [ ] `Platform`
- [ ] `Architecture`
- [ ] `Platforms`
- [ ] `Architectures`
- [ ] `Outputs`
- [ ] `Entry`
- [ ] `Files`
- [ ] `File`
- [ ] `Group`
- [ ] `Compilation`
- [ ] `DefaultTarget`
- [ ] `Targets`
- [ ] `When`
- [ ] `Execute`
- [ ] `Arguments`
- [ ] `WorkingDirectory`
- [ ] `Environment`
- [ ] `Include`
- [ ] `Exclude`
- [ ] `Compiler`
- [ ] `TypeSafety`
- [ ] `WarningsAsErrors`
- [ ] `Nullable`
- [ ] `OverflowChecks`
- [ ] `BoundsChecks`
- [ ] `Configurations`
- [ ] `Debug`
- [ ] `Release`
- [ ] `Development`
- [ ] `Optimization`
- [ ] `DebugSymbols`
- [ ] `Output`
- [ ] `Directory`
- [ ] `IntermediateDirectory`
- [ ] `Name`
- [ ] `Tasks`
- [ ] `Task`
- [ ] `Delete`
- [ ] `Restore`
- [ ] `DependsOn`
- [ ] `Compile`
- [ ] `RunTests`
- [ ] `Package`
- [ ] `Permissions`
- [ ] `Dependencies`
- [ ] `Testing`
- [ ] `Parallel`
- [ ] `true`
- [ ] `false`
- [ ] `Executable`
- [ ] `Library`
- [ ] `Strict`
- [ ] `Enabled`
- [ ] `None`
- [ ] `Speed`
- [ ] `Balanced`
- [ ] `If`
- [ ] `Function`
- [ ] `Const`
- [ ] `Let`

## Project shapes

- [ ] `Project` block
- [ ] `Task` block
- [ ] `Function` block
- [ ] `If` block
- [ ] Property with `:` and an optional `=`
- [ ] Call with `()`
- [ ] Quoted item
- [ ] `Const` and `Let` are consumed and the next name is read

## 3D words from the editor grammar

- [ ] `Scene`
- [ ] `Node`
- [ ] `Mesh`
- [ ] `Camera`
- [ ] `Light`
- [ ] `Material`
- [ ] `Cube`
- [ ] `Sphere`
- [ ] `Transform`
- [ ] `//`
- [ ] `<!-- -->`
- [ ] `{ }`
- [ ] `tag`
- [ ] `number`
- [ ] `string`

## UI document words

Taken from `Editors/vscode/syntaxes/robix-ui.tmLanguage.json`. There is no `UI/*.rx` parser in this folder, so this list does not invent element names.

- [ ] A tag name, `<Name>` or `</Name>`
- [ ] `<!--` until `-->`
- [ ] `{ }` embeds a Robix expression
- [ ] `Binding`
- [ ] `Resource`
- [ ] A double-quoted string
- [ ] `\\` plus the next character inside a string
