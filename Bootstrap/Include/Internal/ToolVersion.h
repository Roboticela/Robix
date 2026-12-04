#ifndef ROBIX_TOOL_VERSION_H
#define ROBIX_TOOL_VERSION_H

namespace robix {
inline constexpr char toolEdition[] = ROBIX_LANGUAGE_EDITION;
inline constexpr char toolRelease[] = ROBIX_TOOLCHAIN_RELEASE;
inline constexpr char toolRuntimeAbi[] = ROBIX_RUNTIME_ABI;
inline constexpr char toolLayoutVersion[] = ROBIX_LAYOUT_VERSION;
inline constexpr char toolLLVMVersion[] = ROBIX_LLVM_VERSION;
inline constexpr char toolReleaseChannel[] = ROBIX_RELEASE_CHANNEL;
inline constexpr char toolManifestSchema[] = ROBIX_MANIFEST_SCHEMA;
inline constexpr char toolBootstrapAbi[] = ROBIX_BOOTSTRAP_ABI;
}

#endif
