#ifndef ROBIX_TOOL_SUPPORT_H
#define ROBIX_TOOL_SUPPORT_H

#include <filesystem>
#include <string>
#include <vector>

namespace robix::driver {
namespace fs = std::filesystem;
using Arguments = std::vector<std::string>;

class Workspace {
public:
    const fs::path directory;
    Workspace();
    ~Workspace();
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;
private:
    static fs::path create();
};

std::string platformName();
fs::path toolDirectory(const char* invocation);
void validateInstallation(const fs::path& directory);
int execute(const Arguments& args, const fs::path& errors = {}, const fs::path& output = {});
std::string tool(const fs::path& base, const char* name);
std::string read(const fs::path& path);
void write(const fs::path& path, const std::string& data);
}

#endif
