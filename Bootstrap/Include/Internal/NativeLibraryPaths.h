#ifndef ROBIX_NATIVE_LIBRARY_PATHS_H
#define ROBIX_NATIVE_LIBRARY_PATHS_H

#include <filesystem>
#include <string>
#include <vector>

namespace robix {

inline std::filesystem::path findNativeArchive(const std::filesystem::path& source,
                                                const std::filesystem::path& filename,
                                                const std::string& target,
                                                const std::vector<std::filesystem::path>& directories) {
    namespace fs = std::filesystem;
    const auto inDirectory = [&](const fs::path& directory) -> fs::path {
        for (const auto& path : {directory / fs::u8path(target) / filename, directory / filename})
            if (fs::is_regular_file(path) && !fs::is_symlink(path)) return fs::absolute(path);
        return {};
    };
    if (const auto local = inDirectory(fs::absolute(source).parent_path()); !local.empty()) return local;
    for (const auto& directory : directories)
        if (const auto match = inDirectory(directory); !match.empty()) return match;
    return {};
}

}

#endif
