# Security reporting

Report suspected vulnerabilities privately to a Robix maintainer through the repository's private vulnerability reporting channel when available. If the repository has no private reporting channel, contact a maintainer privately to arrange one. Keep exploit details and affected users' data out of public issues.

Include the affected Robix revision, host platform, expected behavior, observed behavior, and the smallest triggering source or manifest you can share safely. Remove credentials, personal data, and proprietary code from attachments and logs.

Maintainers should confirm the affected versions and trust boundary, coordinate a fix and disclosure with the reporter, and publish mitigation or upgrade guidance for affected users. Add a regression to `python Bootstrap/Build.py verify` for each confirmed compiler, interpreter, package, or build vulnerability.

## Trust boundaries

- Source runs through the verified frontend by default. Unrestricted foreign calls use `Unsafe`. `ForeignContract Name = ThreadSafe;` allows direct calls for reviewed scalar externs using the default ABI. `CallerSynchronized` requires an `Unsafe` call and synchronization by the caller. These declarations describe promises made by the native implementation.
- Review a project before granting it `--TrustBuild path/to/Project.rxp`. Each workspace member needs its own grant for tasks or custom linker settings. Trusted tasks run with the user's operating-system permissions. Repository credential variables and recognized secret variables are removed from their environment.
- Syntax packages can register declarative aliases and validators. Their compile-time evaluation has fixed input, registration, import, token, and expansion limits. Extensions have no filesystem, network, process, or native callback API. `--TrustPackage Vendor.Name` enables the package's privileged declarative validators.
- To require signed packages, set the repository's `SigningKey` to a pinned OpenSSH Ed25519 public key. `publish --Versioned --SigningKey path/to/key` creates the detached `Package.sig` validated on restore and on use of an installed package. Keep the private key outside the repository.
- Diagnostics and reports redact known credential values. Use `ROBIX_REDACT` with comma-separated environment variable names for additional values the tools should redact. Keep sensitive values out of source, manifests, and native command arguments.
