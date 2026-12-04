#ifndef ROBIX_ENTRY_ARGUMENTS_H
#define ROBIX_ENTRY_ARGUMENTS_H

#include <filesystem>
#include <string>
#include <vector>

namespace robix {
#ifdef _WIN32
inline int utf8Entry(int count, wchar_t** arguments, int (*run)(int, char**)) {
    std::vector<std::string> encoded;
    encoded.reserve(count);
    for (int index = 0; index < count; ++index)
        encoded.push_back(std::filesystem::path(arguments[index]).u8string());
    std::vector<char*> argv;
    argv.reserve(count + 1);
    for (auto& value : encoded) argv.push_back(value.data());
    argv.push_back(nullptr);
    return run(count, argv.data());
}
#endif
}

#ifdef _WIN32
#define ROBIX_ENTRY(run) int wmain(int argc, wchar_t** argv) { return robix::utf8Entry(argc, argv, run); }
#else
#define ROBIX_ENTRY(run) int main(int argc, char** argv) { return run(argc, argv); }
#endif

#endif
