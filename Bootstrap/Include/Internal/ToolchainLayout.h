#ifndef ROBIX_TOOLCHAIN_LAYOUT_H
#define ROBIX_TOOLCHAIN_LAYOUT_H

#include <filesystem>
#include <stdexcept>
#include <string>
#include "Architecture/HostTarget.h"
#include "Architecture/TargetTriple.h"

namespace robix {
inline std::string hostFolder() {
    return ROBIX_HOST_FOLDER;
}

inline const char* nativeTargetTriple() {
    return ROBIX_PROCESS_TRIPLE;
}

inline std::filesystem::path installationRoot(const std::filesystem::path& toolDirectory) {
    const auto parent = toolDirectory.parent_path();
    const auto candidate = toolDirectory.filename() == "Bin" ? parent :
                           parent.filename() == "Library" ? parent.parent_path() : std::filesystem::path{};
    if (!candidate.empty() && std::filesystem::is_regular_file(candidate / "Shared/Distribution.json"))
        return candidate;
    if (!candidate.empty() && !std::filesystem::is_regular_file(toolDirectory / "Host.ll"))
        throw std::runtime_error("incomplete Robix installation: missing Shared/Distribution.json");
    return {};
}

inline std::filesystem::path supportFile(const std::filesystem::path& toolDirectory, const std::string& name) {
    const auto root = installationRoot(toolDirectory);
    if (root.empty()) return toolDirectory / name;
    const auto target = hostFolder();
    if (name == "Host.o") {
#ifdef _WIN32
        const auto suffix = ".lib";
#else
        const auto suffix = ".a";
#endif
        return root / "Library" / target / ("RobixRuntime-" + target + suffix);
    }
    return root / "Shared" / target / name;
}

inline bool insideInstallationLibrary(std::filesystem::path path) {
    while (path.has_relative_path()) {
        const auto parent = path.parent_path();
        if (std::filesystem::is_regular_file(parent / "Shared/Distribution.json")) {
            std::error_code error;
            if (path.filename() == "Library" || std::filesystem::equivalent(path, parent / "Library", error))
                return true;
        }
        path = parent;
    }
    return false;
}
}
#endif
