#ifndef ROBIX_VERIFIED_FRONTEND_H
#define ROBIX_VERIFIED_FRONTEND_H

#include "Terminal.h"
#include "ToolSupport.h"

namespace robix::driver {
int prepareLLVM(const fs::path& base, const fs::path& source, const fs::path& destination,
                const Terminal* terminal = nullptr, const char* label = "LLVM",
                const std::string& cpu = "Generic", const std::string& features = {}, const std::string& target = {});
struct Options {
    bool verify = false, debug = false, script = false, report = false, strict = false, runIR = false;
    bool json = false, version = false, trustIR = false;
    bool freestanding = false, warnRawExit = false, exitTime = false;
    bool interactiveSource = false;
    bool debugInfo = false;
    bool linkMap = false;
    bool trustedAssembly = false;
    int exitReport = -1;
    std::string color = "Auto";
    fs::path packages;
    std::vector<fs::path> libraryDirectories;
    std::vector<fs::path> startupObjects, startupAssembly, wholeArchives;
    fs::path linkerScript;
    std::string emit = "Executable", cpu = "Generic", target, profile = "Development", budget, entryPoint, runtime, allocator;
    Arguments trustedPackages;
    std::string linker = "Default";
    Arguments positional;
    Arguments programArguments;
    std::string features;
    std::string relocation = "Auto", pie = "Auto", codeModel = "Default";
    bool bareMetal() const { return target == "BareMetalX64" || target == "BareMetalARM64"; }
    bool flatImage() const { return emit == "Raw" || emit == "Image"; }
    bool executableOutput() const { return emit == "Executable" || flatImage(); }
    std::string effectiveRelocation() const {
        return relocation == "Auto" ? (freestanding ? "Static" : "PIC") : relocation;
    }
    std::string effectivePIE() const {
        return pie == "Auto" && !freestanding && effectiveRelocation() == "Static" ? "Off" : pie;
    }
};

int generate(const fs::path& base, const fs::path& source, const fs::path& ir,
                    const Options& options, bool library = false,
                    const robix::Terminal* terminal = nullptr, std::string* inspection = nullptr,
                    const std::string& inspectedBinding = {});
int verifyLLVM(const fs::path& ir, const Terminal& terminal, const char* label, bool generated = true,
               const fs::path& scratch = {});
}

#endif
