#ifndef ROBIX_VERIFIED_FRONTEND_H
#define ROBIX_VERIFIED_FRONTEND_H

#include "Terminal.h"
#include "ToolSupport.h"

namespace robix::driver {
int prepareLLVM(const fs::path& base, const fs::path& source, const fs::path& destination,
                const Terminal* terminal = nullptr, const char* label = "LLVM",
                const std::string& cpu = "Generic", const std::string& features = {});
struct Options {
    bool verify = false, debug = false, script = false, report = false, strict = false, runIR = false;
    bool json = false, version = false, trustIR = false;
    bool freestanding = false, warnRawExit = false, exitTime = false;
    bool interactiveSource = false;
    bool debugInfo = false;
    bool linkMap = false;
    int exitReport = -1;
    std::string color = "Auto";
    fs::path packages;
    std::vector<fs::path> libraryDirectories;
    std::string emit = "Executable", cpu = "Generic", target, profile = "Development", budget, entryPoint, runtime, allocator;
    Arguments trustedPackages;
    Arguments positional;
    Arguments programArguments;
    std::string features;
};

int generate(const fs::path& base, const fs::path& source, const fs::path& ir,
                    const Options& options, bool library = false,
                    const robix::Terminal* terminal = nullptr, std::string* inspection = nullptr,
                    const std::string& inspectedBinding = {});
int verifyLLVM(const fs::path& ir, const Terminal& terminal, const char* label, bool generated = true,
               const fs::path& scratch = {});
}

#endif
