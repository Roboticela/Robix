#ifndef ROBIX_TOOLCHAIN_LAYOUT_H
#define ROBIX_TOOLCHAIN_LAYOUT_H

#include <filesystem>
#include <string>

namespace robix {
inline std::string hostFolder() {
#ifdef _WIN32
    return "WindowsX64";
#else
    return "LinuxX64";
#endif
}

inline std::filesystem::path installationRoot(const std::filesystem::path& toolDirectory) {
    const auto parent = toolDirectory.parent_path();
    const auto candidate = toolDirectory.filename() == "Bin" ? parent :
                           parent.filename() == "Library" ? parent.parent_path() : std::filesystem::path{};
    if (!candidate.empty() && std::filesystem::is_regular_file(candidate / "Shared/Distribution.json"))
        return candidate;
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
}
#endif
