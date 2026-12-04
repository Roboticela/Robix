# Edition 1 packages and imports

A managed `.rx` package entry starts with `Package Acme.Tools Version "1.2.0" Edition "1";`. The full identity is case-sensitive and has at least two dot-separated ASCII name segments. Every segment starts with a letter. A package can be compiled as a library or checked in verification mode. A standalone program can omit the header and use its own `Main`. Legacy flat imports resolve one case-sensitive filename without a managed header.

The repository maps `Acme.Tools` to `Acme/Tools.rx` under the selected package root. Bundled `Robix.*` packages resolve from the toolchain. Managed headers must match the requested identity. Versions use canonical `major.minor.patch` components. An import can require an exact version or use `^` for the supported compatibility range.

## Files and scope

The entry may list sibling files with `Source "Numbers.rx";` after all imports and before any declarations. Each listed part carries the same package header, version, and edition, then contains declarations. The compiler processes parts in listed order, followed by the entry's declarations. All parts share the package root scope and its imports. The entry and parts can declare unique `Namespace` and `Module` blocks. Nested declarations use the nearest enclosing package scope first. A module may contain declarations and cannot contain another namespace or module. The entry plus its parts can contain up to 32 sources. Source filenames use exact spelling, and lookup rejects linked files.

Both publication modes collect these parts in the same order and verify the assembled source before installation. The resulting package retains the existing single-file repository and versioned bundle formats.

## Imports

| Form | Binding |
| --- | --- |
| `Import Acme.Tools;` | Exposes public declarations via the package qualifier. |
| `Import Acme.Tools As Tools;` | Binds `Tools` as a qualifier for public declarations. |
| `Import Acme.Tools.{Numbers.Add, Count};` | Brings the selected public declarations into unqualified lookup by their final names. |
| `Import Acme.Tools.*;` | Brings the package's public root value and type declarations into unqualified lookup. Nested declarations and syntax are excluded. |
| `Import Syntax Acme.Tools;` | Enables the package's registered syntax, operators, and attributes. |
| `Import Syntax Acme.Tools.{Choose, When};` | Enables only the listed syntax exports. |

Place imports at the beginning of the entry, after the optional package header and language profile. During import discovery the bootstrap reads the [fixed package grammar](PackageGrammar.ebnf) with the kernel lexer. Imported syntax cannot define import directives or change how the prefix is parsed. An optional `Version "1.2.0"` follows the package name or selector and precedes `As`. Alias qualifiers and selective or wildcard value imports grant only their stated value access. Syntax imports activate syntax without granting ordinary access to the package's values and types. In the default compatibility profile, ordinary imports of `Robix.Language` and flat packages also enable their syntax, and ordinary managed imports enable their registered attributes. The [syntax registry](SyntaxRegistry.md) defines the other profiles and the bundled namespaces.

Repeating an import is idempotent, and every explicit version constraint must match the installed package. Imports validate aliases and requested exports immediately. Colliding imported syntax or qualifiers are rejected at the import site. Multiple value imports can supply the same unqualified name. A visible local or package declaration takes precedence. Otherwise a use with multiple distinct candidates reports all candidates in spelling order. Importing the same declaration by several routes counts as one candidate.

Declarations are visible to direct importers through their selected binding forms. `Private` restricts a managed package's functions, constants, classes, structs, enums, and interfaces to that package, including its other files. A package's dependencies never become qualified imports for its consumers. The loader rejects cycles, reporting the chain of imports. Missing packages produce `Package005` at the import site, with an additional case-spelling warning when applicable. Misplaced directives produce `Package010`. Ambiguity, out-of-scope symbols, unknown syntax exports, cycles, and invalid source parts produce `Package011` through `Package015`, respectively.
