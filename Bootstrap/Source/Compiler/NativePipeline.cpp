#include "CompilerNative.h"
#include "ToolchainLayout.h"
#include <sstream>

namespace robix::driver {
static void linkMapOptions(const CompilationContext& context, Arguments& link) {
    if (!context.options.linkMap) return;
#ifdef _WIN32
    link.push_back("-Wl,/map:" + (context.work / "Link.map").u8string());
#else
    link.push_back("-Wl,-Map," + (context.work / "Link.map").u8string());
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

int emitObject(const CompilationContext& context, const fs::path& object) {
    const auto& profile = context.options.profile;
    const auto level = profile == "Debug" ? "None" : profile == "Release" ? "Aggressive" : "Default";
    return execute({tool(context.base, "EmitObject"), context.ir.u8string(), object.u8string(), level, "Generic",
                    "--Cpu", context.options.cpu, "--Features", context.options.features});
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
    link.insert(link.end(), {"-o", executable.u8string()});
    return execute(link);
}

int emitExecutable(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / ("Program" + context.output.extension().u8string());
    const auto status = linkExecutable(context, object, artifact);
    if (!status) {
        copyLinkMap(context);
        fs::copy_file(artifact, context.output, fs::copy_options::overwrite_existing);
    }
    return status;
}

int emitStaticLibrary(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / ("Library" + context.output.extension().u8string());
    const auto status = execute({"llvm-ar", "rcsD", artifact.u8string(), object.u8string()});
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
    for (std::string line; std::getline(symbols, line);) {
        std::istringstream fields(line);
        std::string name, kind;
        if (fields >> name >> kind && kind == "T" && name.rfind("Robix.", 0) == 0)
            link.push_back("-Wl,/export:" + name);
    }
    link.insert(link.end(), {"-fuse-ld=lld", "-Wl,/Brepro"});
    const auto importLibrary = context.work / fs::u8path(context.output.stem().u8string() + ".Import.lib");
    link.push_back("-Wl,/implib:" + importLibrary.u8string());
    if (context.options.debugInfo) link.push_back("-Wl,/debug:dwarf");
#else
    link.push_back("-Wl,-soname," + context.output.filename().u8string());
#endif
    linkMapOptions(context, link);
    link.insert(link.end(), {"-o", artifact.u8string()});
    const auto status = execute(link);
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
