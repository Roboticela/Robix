#include "CompilerNative.h"
#include "ToolchainLayout.h"
#include "Secret.h"
#include "NativeAbi.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>

namespace robix::driver {
static int runNativeLink(const CompilationContext& context, const Arguments& command) {
    const auto errors = context.work / "Link.stderr";
    const auto output = context.work / "Link.stdout";
    const int status = execute(command, errors, output);
    const auto diagnostics = fs::is_regular_file(errors) ? read(errors) : std::string{};
    const auto standard = fs::is_regular_file(output) ? read(output) : std::string{};
    std::cerr << robix::redact(diagnostics);
    std::cout << robix::redact(standard);
    if (!status) return 0;
    auto report = diagnostics + standard;
    std::transform(report.begin(), report.end(), report.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (report.find("duplicate symbol") != std::string::npos || report.find("multiple definition") != std::string::npos ||
        report.find("lnk2005") != std::string::npos)
        std::cerr << "Native002: duplicate native symbol\n";
    else if (report.find("undefined symbol") != std::string::npos || report.find("undefined reference") != std::string::npos ||
             report.find("unresolved external") != std::string::npos)
        std::cerr << "Native005: unresolved native symbol\n";
    return status;
}

static void linkMapOptions(const CompilationContext& context, Arguments& link) {
    if (!context.options.linkMap) return;
#ifdef _WIN32
    link.push_back("-Wl,/map:" + (context.work / "Link.map").u8string());
#else
    link.push_back("-Wl,-Map," + (context.work / "Link.map").u8string());
#endif
}

static bool eliminateUnused(const CompilationContext& context) {
    return context.options.profile == "Release" || context.options.profile == "MinSize";
}

static void eliminationOptions(const CompilationContext& context, Arguments& link) {
    if (!eliminateUnused(context)) return;
#ifdef _WIN32
    link.push_back("-Wl,/opt:ref");
#else
    link.push_back("-Wl,--gc-sections");
#endif
}

static void copyLinkMap(const CompilationContext& context) {
    if (context.options.linkMap)
        fs::copy_file(context.work / "Link.map", fs::u8path(context.output.u8string() + ".map"), fs::copy_options::overwrite_existing);
}

void writeLLVM(const CompilationContext& context) {
    write(context.output, read(context.ir));
}

int optimizeLLVM(CompilationContext& context) {
    Arguments passes;
    if (read(context.ir).find("\n; robix.packages") != std::string::npos) passes.emplace_back("globaldce");
    if (context.options.profile == "Release") passes.emplace_back("default<O2>");
    if (context.options.profile == "MinSize") passes.emplace_back("default<Oz>");
    if (passes.empty()) return 0;
    std::string pipeline = "-passes=verify";
    for (const auto& pass : passes) pipeline += "," + pass;
    const auto result = context.work / "Optimized.ll";
    const auto status = execute({"opt", pipeline + ",verify", "-S", context.ir.u8string(), "-o", result.u8string()});
    if (!status) context.ir = result;
    return status;
}

int emitObject(const CompilationContext& context, const fs::path& object, bool assembly) {
    const auto& profile = context.options.profile;
    const auto level = profile == "Debug" ? "None" : profile == "Release" ? "Aggressive" : "Default";
    Arguments command{tool(context.base, "EmitObject")};
    if (assembly) command.push_back("--Assembly");
    command.insert(command.end(), {context.ir.u8string(), object.u8string(), level, "Generic",
                                   "--Cpu", context.options.cpu, "--Features", context.options.features});
    if (context.options.emit == "Object" || context.options.emit == "Static" || context.options.emit == "Shared")
        command.insert(command.end(), {"--Relocation", "PIC"});
    if (eliminateUnused(context))
        command.insert(command.end(), {"--FunctionSections", "On"});
    return execute(command);
}

int checkNativeArtifact(const CompilationContext& context, const fs::path& path, const std::string& kind) {
    return execute({tool(context.base, "EmitObject"), "--CheckArtifact", path.u8string(), "--Kind", kind,
                    "--Target", robix::nativeTargetTriple()});
}

int linkExecutable(const CompilationContext& context, const fs::path& object, const fs::path& executable) {
    Arguments link{"clang", "-target", robix::nativeTargetTriple(), object.u8string()};
    if (!context.options.freestanding) link.push_back(robix::supportFile(context.base, "Host.o").u8string());
    for (const auto& library : context.nativeLibraries) link.push_back(library.u8string());
#ifdef _WIN32
    link.insert(link.end(), {"-fuse-ld=lld", "-Wl,/Brepro"});
    if (context.options.debugInfo) link.push_back("-Wl,/debug:dwarf");
#endif
    if (context.options.freestanding) {
        link.push_back("-nostdlib");
#ifdef _WIN32
        link.insert(link.end(), {"-Wl,/entry:" + context.options.entryPoint, "-Wl,/subsystem:console", "-Wl,/nodefaultlib"});
#else
        link.insert(link.end(), {"-static", "-Xlinker", "-e", "-Xlinker", context.options.entryPoint});
#endif
    }
    linkMapOptions(context, link);
    eliminationOptions(context, link);
    link.insert(link.end(), {"-o", executable.u8string()});
    return runNativeLink(context, link);
}

int emitExecutable(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / ("Program" + context.output.extension().u8string());
    auto status = linkExecutable(context, object, artifact);
    if (!status) status = checkNativeArtifact(context, artifact, "Executable");
    if (!status) {
        copyLinkMap(context);
        fs::copy_file(artifact, context.output, fs::copy_options::overwrite_existing);
    }
    return status;
}

int emitStaticLibrary(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / ("Library" + context.output.extension().u8string());
    auto status = execute({"llvm-ar", "rcsD", artifact.u8string(), object.u8string()});
    if (!status) status = checkNativeArtifact(context, artifact, "Static");
    if (!status) fs::copy_file(artifact, context.output, fs::copy_options::overwrite_existing);
    return status;
}

int emitSharedLibrary(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / context.output.filename();
    Arguments link{"clang", "-target", robix::nativeTargetTriple(), "-shared",
                   object.u8string(), robix::supportFile(context.base, "Host.o").u8string()};
    for (const auto& library : context.nativeLibraries) link.push_back(library.u8string());
#ifdef _WIN32
    const auto exports = context.work / "Exports.txt";
    const auto listed = execute({"llvm-nm", "--format=posix", "--extern-only", "--defined-only", object.u8string()}, {}, exports);
    if (listed) return listed;
    std::istringstream symbols(read(exports));
    bool hasManagedExports = false;
    for (std::string line; std::getline(symbols, line);) {
        std::istringstream fields(line);
        std::string name, kind;
        if (fields >> name >> kind && kind == "T" &&
            (name.rfind("Robix.", 0) == 0 || name.find(".$pkg$") != std::string::npos)) {
            hasManagedExports = true;
            link.push_back("-Wl,/export:" + name);
        }
    }
    link.insert(link.end(), {"-fuse-ld=lld", "-Wl,/Brepro"});
    link.push_back("-Wl,/export:" ROBIX_NATIVE_RUNTIME_SYMBOL_NAME);
    const auto importLibrary = context.work / fs::u8path(context.output.stem().u8string() + ".Import.lib");
    link.push_back("-Wl,/implib:" + importLibrary.u8string());
    if (context.options.debugInfo) link.push_back("-Wl,/debug:dwarf");
#else
    link.insert(link.end(), {"-Xlinker", "-soname", "-Xlinker", context.output.filename().u8string()});
#endif
    linkMapOptions(context, link);
    eliminationOptions(context, link);
    link.insert(link.end(), {"-o", artifact.u8string()});
    auto status = runNativeLink(context, link);
    if (!status) status = checkNativeArtifact(context, artifact, "Shared");
#ifdef _WIN32
    if (!status && fs::is_regular_file(importLibrary)) status = checkNativeArtifact(context, importLibrary, "Import");
    else if (!status && hasManagedExports) {
        std::cerr << "Native006: Windows linker did not generate the requested import library\n";
        status = 1;
    }
#endif
    if (!status) {
        copyLinkMap(context);
#ifdef _WIN32
        if (fs::is_regular_file(importLibrary))
            fs::copy_file(importLibrary, context.output.parent_path() / importLibrary.filename(),
                          fs::copy_options::overwrite_existing);
#endif
        fs::copy_file(artifact, context.output, fs::copy_options::overwrite_existing);
    }
    return status;
}
}
