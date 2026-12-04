#include "ToolSupport.h"
#include "ToolchainLayout.h"
#include "ToolVersion.h"
#include <charconv>
#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string_view>

using namespace robix::driver;

static bool runtimeArchive(const fs::path& file) {
    if (fs::file_size(file) > 64 * 1024 * 1024) return false;
    const auto bytes = read(file);
    const std::string_view archive = bytes;
    if (archive.substr(0, 8) != "!<arch>\n") return false;
    size_t offset = 8, members = 0;
    while (offset < archive.size()) {
        const auto header = archive.substr(offset, 60);
        if (header.size() != 60 || header.substr(58) != "`\n") return false;
        auto name = header.substr(0, 16);
        while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
        auto size = header.substr(48, 10);
        while (!size.empty() && size.back() == ' ') size.remove_suffix(1);
        while (!size.empty() && size.front() == ' ') size.remove_prefix(1);
        size_t length = 0;
        const auto result = std::from_chars(size.data(), size.data() + size.size(), length);
        offset += 60;
        if (result.ec != std::errc{} || result.ptr != size.data() + size.size() || length > archive.size() - offset)
            return false;
        if (name != "/" && name != "//" && name != "/SYM64/") {
            const auto object = archive.substr(offset, length);
#ifdef _WIN32
            if (length < 20 || object.substr(0, 2) != std::string_view("\x64\x86", 2)) return false;
#else
            if (length < 64 || object.substr(0, 6) != "\x7f" "ELF\x02\x01" ||
                object.substr(16, 4) != std::string_view("\x01\0\x3e\0", 4)) return false;
#endif
            ++members;
        }
        offset += length + length % 2;
    }
    return members != 0 && offset == archive.size();
}

static bool runtimeIR(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    constexpr std::string_view key = "target triple = \"";
    std::string line;
    for (int index = 0; index < 16 && std::getline(input, line); ++index) {
        if (line.rfind(key, 0) != 0) continue;
        const auto end = line.find('"', key.size());
        if (end == std::string::npos) return false;
        const auto triple = std::string_view(line).substr(key.size(), end - key.size());
#ifdef _WIN32
        return triple.substr(0, 7) == "x86_64-" && triple.find("-windows-msvc") != std::string_view::npos;
#else
        return triple.substr(0, 7) == "x86_64-" && triple.find("-linux-gnu") != std::string_view::npos;
#endif
    }
    return false;
}

void robix::driver::validateInstallation(const fs::path& directory) {
    const auto root = robix::installationRoot(directory);
    if (root.empty()) return;
    const auto host = robix::hostFolder();
#ifdef _WIN32
    const std::string abi = "MSVC", suffix = ".exe";
#else
    const std::string abi = "GNU", suffix;
#endif
    const auto prefix = std::string("LayoutVersion=") + robix::toolLayoutVersion + "\n";
    const auto expected = prefix + "Target=" + host + "\nPlatformAbi=" + abi +
        "\nLanguageEdition=" + robix::toolEdition + "\nRuntimeAbi=" + robix::toolRuntimeAbi +
        "\nToolchainRelease=" + robix::toolRelease + "\nLLVMVersion=" + robix::toolLLVMVersion +
        "\nReleaseChannel=" + robix::toolReleaseChannel + "\nManifestSchema=" + robix::toolManifestSchema +
        "\nBootstrapAbi=" + robix::toolBootstrapAbi + "\n";
    const auto startup = root / "Shared/Toolchain.id";
    if (!fs::is_regular_file(startup) || fs::is_symlink(startup) || fs::file_size(startup) > 4096)
        throw std::runtime_error("incomplete Robix installation: missing or invalid Shared/Toolchain.id");
    if (read(startup) != expected)
        throw std::runtime_error("incompatible Robix installation identity for " + host);
    for (const auto* folder : {"Bin", "Packages/Builtin", "Packages/Installed", "Shared", "Library", "Documentation"}) {
        if (!fs::is_directory(root / folder) || fs::is_symlink(root / folder))
            throw std::runtime_error(std::string("incomplete Robix installation: missing ") + folder);
    }
    const auto library = root / "Library" / host;
    const auto support = root / "Shared" / host;
    const auto runtime = robix::supportFile(directory, "Host.o");
    for (const auto& file : {root / "Bin" / ("Robix" + suffix), root / "Bin" / ("Robixc" + suffix),
                             library / ("Seed" + suffix), library / ("EmitObject" + suffix),
                             support / "Host.ll", support / "InterpreterMemory.ll", support / "Target.id",
                             runtime, root / "Packages/Builtin/Catalog.json"}) {
        if (!fs::is_regular_file(file) || fs::canonical(file) != file || fs::is_symlink(file))
            throw std::runtime_error("incomplete Robix installation: missing or linked " + file.filename().u8string());
    }
    if (fs::file_size(support / "Target.id") > 1024 ||
        read(support / "Target.id") != "Target=" + host + "\nPlatformAbi=" + abi + "\n" ||
        !runtimeIR(support / "Host.ll") || !runtimeIR(support / "InterpreterMemory.ll") ||
        !runtimeArchive(runtime))
        throw std::runtime_error("incompatible Robix runtime support for " + host);
}

std::string robix::driver::tool(const fs::path& base, const char* name) {
    const auto root = robix::installationRoot(base);
    const auto directory = root.empty() ? base : root / "Library" / robix::hostFolder();
#ifdef _WIN32
    return (directory / (std::string(name) + ".exe")).u8string();
#else
    return (directory / name).u8string();
#endif
}

robix::driver::Workspace::Workspace() : directory(create()) {}
robix::driver::Workspace::~Workspace() { std::error_code error; fs::remove_all(directory, error); }

fs::path robix::driver::Workspace::create() {
    std::random_device random;
    for (int attempt = 0; attempt < 20; ++attempt) {
        auto candidate = fs::temp_directory_path() / ("Robix-" + std::to_string(random()));
        if (fs::create_directory(candidate)) return candidate;
    }
    throw std::runtime_error("cannot create a temporary workspace");
}

std::string robix::driver::read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot read " + path.u8string());
    return {std::istreambuf_iterator<char>(file), {}};
}

void robix::driver::write(const fs::path& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary);
    file << data;
    file.close();
    if (!file) throw std::runtime_error("cannot write " + path.u8string());
}
