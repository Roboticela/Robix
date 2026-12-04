#include "CompilerDriver.h"
#include "CompilerWarnings.h"
#include "ToolchainLayout.h"
#include "Architecture/TargetTriple.h"
#include <cctype>
#include <stdexcept>

namespace robix::driver {
bool parseCompilerOption(Options& options, const std::string& argument, const Parameter& parameter) {
    if (argument == "--Runtime") options.runtime = parameter();
    else if (argument == "--Emit") options.emit = parameter();
    else if (argument == "--Cpu") options.cpu = parameter();
    else if (argument == "--Features") options.features = parameter();
    else if (argument == "--Target") options.target = parameter();
    else if (argument == "--Profile") options.profile = parameter();
    else if (argument == "--DebugInfo") options.debugInfo = true;
    else if (argument == "--LinkMap") options.linkMap = true;
    else if (argument == "--RawExitWarning") {
        const auto value = parameter();
        if (value != "On" && value != "Off") throw std::runtime_error("RawExitWarning must be On or Off");
        options.warnRawExit = value == "On";
    } else if (argument == "--Freestanding") options.freestanding = true;
    else if (argument == "--EntryPoint") options.entryPoint = parameter();
    else return false;
    return true;
}

void validateCompilerOptions(Options& options) {
    options.warnRawExit = enableRawExitWarning(options.warnRawExit, options.freestanding, options.emit);
    if (!options.target.empty() && options.target != robix::hostFolder() &&
        !robix_matches_process_triple(options.target.c_str()))
        throw PlatformError("Target002", "target " + options.target +
                            " is unsupported by the native compiler on " + robix::hostFolder());
    if (options.profile != "Development" && options.profile != "Debug" &&
        options.profile != "Release" && options.profile != "MinSize")
        throw std::runtime_error("Profile must be Development, Debug, Release or MinSize");
    if (options.emit != "Executable" && options.emit != "Object" && options.emit != "IR" &&
        options.emit != "Static" && options.emit != "Shared" && options.emit != "Bitcode" && options.emit != "Assembly")
        throw std::runtime_error("Emit must be Executable, Object, IR, Bitcode, Assembly, Static or Shared");
    if (options.linkMap && options.emit != "Executable" && options.emit != "Shared")
        throw std::runtime_error("LinkMap requires an executable or shared library");
    if (options.freestanding && options.emit == "Shared")
        throw std::runtime_error("freestanding shared libraries are unsupported");
    if (!options.entryPoint.empty() &&
        (!options.freestanding || options.emit != "Executable" ||
         options.entryPoint.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos ||
         std::isdigit(static_cast<unsigned char>(options.entryPoint.front()))))
        throw std::runtime_error("EntryPoint requires a valid symbol and freestanding executable output");
}
}
