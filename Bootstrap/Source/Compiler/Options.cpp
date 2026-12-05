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
    else if (argument == "--Linker") options.linker = parameter();
    else if (argument == "--Relocation") options.relocation = parameter();
    else if (argument == "--PIE") options.pie = parameter();
    else if (argument == "--CodeModel") options.codeModel = parameter();
    else if (argument == "--StartupObject") options.startupObjects.push_back(fs::absolute(fs::u8path(parameter())));
    else if (argument == "--StartupAssembly") options.startupAssembly.push_back(fs::absolute(fs::u8path(parameter())));
    else if (argument == "--TrustedAssembly") options.trustedAssembly = true;
    else if (argument == "--WholeArchive") options.wholeArchives.push_back(fs::absolute(fs::u8path(parameter())));
    else if (argument == "--LinkerScript") options.linkerScript = fs::absolute(fs::u8path(parameter()));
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
    if (options.linker != "Default" && options.linker != "LLD" && options.linker != "System")
        throw std::runtime_error("Linker must be Default, LLD or System");
    options.warnRawExit = enableRawExitWarning(options.warnRawExit, options.freestanding, options.emit);
    if (options.target == "x86_64-unknown-none-elf") options.target = "BareMetalX64";
    if (options.target == "aarch64-none-elf") options.target = "BareMetalARM64";
    if (options.bareMetal() && (!options.freestanding || options.cpu == "Native" || options.linker == "System"))
        throw PlatformError("Target002", "bare-metal targets require Freestanding, a target CPU and LLD");
    if (!options.bareMetal() && !options.target.empty() && options.target != robix::hostFolder() &&
        !robix_matches_process_triple(options.target.c_str()))
        throw PlatformError("Target002", "target " + options.target +
                            " is unsupported by the native compiler on " + robix::hostFolder());
    if (options.profile != "Development" && options.profile != "Debug" &&
        options.profile != "Release" && options.profile != "MinSize")
        throw std::runtime_error("Profile must be Development, Debug, Release or MinSize");
    if (options.emit != "Executable" && options.emit != "Object" && options.emit != "IR" &&
        options.emit != "Static" && options.emit != "Shared" && options.emit != "Bitcode" &&
        options.emit != "Assembly" && !options.flatImage())
        throw std::runtime_error("Emit must be Executable, Object, IR, Bitcode, Assembly, Static, Shared, Raw or Image");
    if (options.flatImage() && !options.freestanding)
        throw std::runtime_error("Raw and Image require Freestanding");
#ifdef _WIN32
    if (options.flatImage() && !options.bareMetal())
        throw std::runtime_error("native Raw and Image require an ELF target; use the managed build for PE image packaging");
#endif
    if (options.linkMap && !options.executableOutput() && options.emit != "Shared")
        throw std::runtime_error("LinkMap requires an executable or shared library");
    if ((!options.startupObjects.empty() || !options.startupAssembly.empty()) &&
        (!options.freestanding || !options.executableOutput()))
        throw std::runtime_error("startup inputs require a freestanding executable");
    if (!options.startupAssembly.empty() && !options.trustedAssembly)
        throw std::runtime_error("StartupAssembly requires --TrustedAssembly");
    if (!options.wholeArchives.empty() && !options.executableOutput() && options.emit != "Shared")
        throw std::runtime_error("WholeArchive requires a linked output");
    if (!options.linkerScript.empty()) {
#ifdef _WIN32
        if (!options.bareMetal()) throw std::runtime_error("LinkerScript requires an ELF target");
#endif
        if (!options.freestanding || !options.executableOutput() || !fs::is_regular_file(options.linkerScript))
            throw std::runtime_error("LinkerScript requires an existing script and a freestanding executable");
    }
    if (options.freestanding && options.emit == "Shared")
        throw std::runtime_error("freestanding shared libraries are unsupported");
    if (options.relocation != "Auto" && options.relocation != "Static" && options.relocation != "PIC")
        throw std::runtime_error("Relocation must be Auto, Static or PIC");
    if (options.pie != "Auto" && options.pie != "On" && options.pie != "Off")
        throw std::runtime_error("PIE must be Auto, On or Off");
    if (options.pie != "Auto" && !options.executableOutput())
        throw std::runtime_error("PIE applies to executable output");
    if (options.pie == "On" && (options.freestanding || options.effectiveRelocation() != "PIC"))
        throw std::runtime_error("PIE On requires hosted executable output and PIC relocation");
    if (options.emit == "Shared" && options.effectiveRelocation() != "PIC")
        throw std::runtime_error("shared libraries require PIC relocation");
    if (options.codeModel != "Default" && options.codeModel != "Small" && options.codeModel != "Large")
        throw std::runtime_error("CodeModel must be Default, Small or Large");
    if (options.codeModel == "Large" && options.effectiveRelocation() != "Static")
        throw std::runtime_error("Large code model requires static relocation on an ELF target");
#ifdef _WIN32
    if (options.codeModel == "Large" && !options.bareMetal())
        throw std::runtime_error("Large code model requires an ELF target");
#endif
    if (!options.entryPoint.empty() &&
        (!options.freestanding || !options.executableOutput() ||
         options.entryPoint.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos ||
         std::isdigit(static_cast<unsigned char>(options.entryPoint.front()))))
        throw std::runtime_error("EntryPoint requires a valid symbol and freestanding executable output");
}
}
