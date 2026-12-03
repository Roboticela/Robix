#ifndef ROBIX_PACKAGE_H
#define ROBIX_PACKAGE_H

#include <array>
#include <charconv>
#include <filesystem>
#include <string>
#include <string_view>

namespace robix {

struct PackageVersion {
    std::array<unsigned, 3> parts{};

    static bool parse(std::string_view text, PackageVersion& version) {
        for (size_t index = 0; index < version.parts.size(); ++index) {
            const auto dot = text.find('.');
            if ((dot == std::string_view::npos) != (index == 2)) return false;
            const auto part = text.substr(0, dot);
            if (part.empty() || (part.size() > 1 && part.front() == '0')) return false;
            const auto result = std::from_chars(part.data(), part.data() + part.size(), version.parts[index]);
            if (result.ec != std::errc{} || result.ptr != part.data() + part.size()) return false;
            if (dot != std::string_view::npos) text.remove_prefix(dot + 1);
        }
        return true;
    }

    static bool satisfies(const std::string& installed, std::string_view requested) {
        if (requested.empty()) return true;
        const bool compatible = requested.front() == '^';
        if (compatible) requested.remove_prefix(1);
        PackageVersion current, minimum;
        if (!parse(installed, current) || !parse(requested, minimum)) return false;
        if (!compatible) return current.parts == minimum.parts;
        if (current.parts < minimum.parts || current.parts[0] != minimum.parts[0]) return false;
        if (minimum.parts[0]) return true;
        if (current.parts[1] != minimum.parts[1]) return false;
        return minimum.parts[1] || current.parts[2] == minimum.parts[2];
    }
};

inline bool packageName(const std::string& name) {
    bool first = true;
    for (unsigned char ch : name) {
        if (ch == '.' && !first) { first = true; continue; }
        const bool letter = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
        if (first ? !letter : !(letter || (ch >= '0' && ch <= '9') || ch == '_')) return false;
        first = false;
    }
    return !first;
}

struct PackageFile {
    std::filesystem::path location;
    std::string caseMatch;
};

inline PackageFile findPackage(const std::filesystem::path& root, const std::string& qualified) {
    if (!packageName(qualified) || !std::filesystem::is_directory(root)) return {};
    auto location = std::filesystem::canonical(root);
    size_t first = 0;
    for (;;) {
        const auto dot = qualified.find('.', first);
        const bool final = dot == std::string::npos;
        const auto name = qualified.substr(first, final ? dot : dot - first) + (final ? ".rx" : "");
        std::filesystem::path match;
        std::string similar;
        for (const auto& item : std::filesystem::directory_iterator(location)) {
            const auto spelling = item.path().filename().string();
            if (name == spelling) { match = item.path(); break; }
            auto asciiFold = [](std::string value) {
                for (char& ch : value)
                    if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
                return value;
            };
            if (asciiFold(name) == asciiFold(spelling) && (similar.empty() || spelling < similar)) similar = spelling;
        }
        if (match.empty()) return {{}, similar};
        if (std::filesystem::is_symlink(match)) return {};
        if (final) return std::filesystem::is_regular_file(match) ? PackageFile{match, {}} : PackageFile{};
        if (!std::filesystem::is_directory(match)) return {};
        location = match;
        first = dot + 1;
    }
}

}
#endif
