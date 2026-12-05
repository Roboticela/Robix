#include "CompilerNative.h"
#include "ToolchainLayout.h"
#include "Secret.h"
#include "NativeAbi.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>

namespace robix::driver {
static const char* targetTriple(const Options& options) {
    if (options.target == "BareMetalX64") return "x86_64-unknown-none-elf";
    if (options.target == "BareMetalARM64") return "aarch64-none-elf";
    return robix::nativeTargetTriple();
}

static int runNativeLink(const CompilationContext& context, const Arguments& command) {
    const auto errors = context.work / "Link.stderr";
    const auto output = context.work / "Link.stdout";
    const int status = execute(command, errors, output);
    const auto diagnostics = fs::is_regular_file(errors) ? read(errors) : std::string{};
    const auto standard = fs::is_regular_file(output) ? read(output) : std::string{};
    if (!status || !context.options.json) {
        std::cerr << robix::redact(diagnostics);
        std::cout << robix::redact(standard);
    }
    if (!status) return 0;
    auto report = diagnostics + standard;
    std::transform(report.begin(), report.end(), report.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const char* code = "Link002";
    const char* message = "Native linker failed";
    if (report.find("duplicate symbol") != std::string::npos || report.find("multiple definition") != std::string::npos ||
        report.find("lnk2005") != std::string::npos) {
        code = "Native002";
        message = "Duplicate native symbol";
    }
    else if (report.find("undefined symbol") != std::string::npos || report.find("undefined reference") != std::string::npos ||
             report.find("unresolved external") != std::string::npos) {
        code = "Native005";
        message = "Unresolved native symbol";
    } else if (report.find("relocation") != std::string::npos) {
        code = "Link003";
        message = "Native linker rejected a relocation";
    }
    robix::Terminal(context.options.color, context.options.json).diagnostic(
        {robix::Severity::Error, "Robixc", code, robix::redact(diagnostics.empty() ? standard : diagnostics), message});
    return status;
}

static void linkMapOptions(const CompilationContext& context, Arguments& link) {
    if (!context.options.linkMap) return;
#ifdef _WIN32
    link.insert(link.end(), {"-Xlinker", "/map:" + (context.work / "Link.map").u8string()});
#else
    link.insert(link.end(), {"-Xlinker", "-Map", "-Xlinker", (context.work / "Link.map").u8string()});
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

static void platformLinkerOptions(const CompilationContext& context, Arguments& link) {
#ifdef _WIN32
    link.insert(link.end(), {context.options.linker == "System" ? "-fuse-ld=link" : "-fuse-ld=lld", "-Wl,/Brepro"});
#else
    if (context.options.linker == "LLD") link.push_back("-fuse-ld=lld");
#endif
}

static void appendWholeArchives(const CompilationContext& context, Arguments& link) {
    if (context.options.wholeArchives.empty()) return;
#ifdef _WIN32
    for (const auto& path : context.options.wholeArchives)
        link.insert(link.end(), {"-Xlinker", "/wholearchive:" + path.u8string()});
#else
    link.push_back("-Wl,--whole-archive");
    for (const auto& path : context.options.wholeArchives) link.push_back(path.u8string());
    link.push_back("-Wl,--no-whole-archive");
#endif
}

static void copyLinkMap(const CompilationContext& context) {
    if (!context.options.linkMap) return;
    const auto map = context.work / "Link.map";
    if (!fs::is_regular_file(map) || fs::file_size(map) == 0)
        throw std::runtime_error("Link004: linker did not produce the requested map");
    fs::copy_file(map, fs::u8path(context.output.u8string() + ".map"), fs::copy_options::overwrite_existing);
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
                                   "--Cpu", context.options.cpu, "--Features", context.options.features,
                                   "--Target", targetTriple(context.options),
                                   "--Relocation", context.options.effectiveRelocation(), "--CodeModel", context.options.codeModel});
    if (eliminateUnused(context))
        command.insert(command.end(), {"--FunctionSections", "On"});
    return execute(command);
}

int checkNativeArtifact(const CompilationContext& context, const fs::path& path, const std::string& kind) {
    return execute({tool(context.base, "EmitObject"), "--CheckArtifact", path.u8string(), "--Kind", kind,
                    "--Target", targetTriple(context.options)});
}

int linkExecutable(const CompilationContext& context, const fs::path& object, const fs::path& executable) {
    const auto& options = context.options;
    const auto triple = targetTriple(options);
    Arguments startupInputs;
    for (const auto& startup : options.startupObjects) startupInputs.push_back(startup.u8string());
    size_t index = 0;
    for (const auto& assembly : options.startupAssembly) {
        if ((assembly.extension() != ".s" && assembly.extension() != ".asm") || !fs::is_regular_file(assembly))
            throw std::runtime_error("StartupAssembly requires an existing .s or .asm source");
        const auto startup = context.work / ("Startup" + std::to_string(index++) + ".o");
        auto status = execute({"clang", "-target", triple, "-x", "assembler", "-c",
                               assembly.u8string(), "-o", startup.u8string()});
        if (!status) status = checkNativeArtifact(context, startup, "Object");
        if (status) return status;
        startupInputs.push_back(startup.u8string());
    }
    if (options.bareMetal()) {
#ifdef _WIN32
        const auto elfLinker = "ld.lld.exe";
#else
        const auto elfLinker = "ld.lld";
#endif
        Arguments link{elfLinker, "-m", options.target == "BareMetalX64" ? "elf_x86_64" : "aarch64elf",
                       "--build-id=none", "-e", options.entryPoint};
        if (!options.linkerScript.empty()) link.insert(link.end(), {"-T", options.linkerScript.u8string()});
        if (options.linkMap) link.insert(link.end(), {"-Map", (context.work / "Link.map").u8string()});
        if (eliminateUnused(context)) link.push_back("--gc-sections");
        link.insert(link.end(), startupInputs.begin(), startupInputs.end());
        link.push_back(object.u8string());
        if (!options.wholeArchives.empty()) {
            link.push_back("--whole-archive");
            for (const auto& archive : options.wholeArchives) link.push_back(archive.u8string());
            link.push_back("--no-whole-archive");
        }
        for (const auto& archive : context.nativeLibraries) link.push_back(archive.u8string());
        link.insert(link.end(), {"-o", executable.u8string()});
        return runNativeLink(context, link);
    }
    Arguments link{"clang", "-target", triple};
    link.insert(link.end(), startupInputs.begin(), startupInputs.end());
    link.push_back(object.u8string());
    if (!context.options.freestanding) link.push_back(robix::supportFile(context.base, "Host.o").u8string());
    appendWholeArchives(context, link);
    for (const auto& library : context.nativeLibraries) link.push_back(library.u8string());
    platformLinkerOptions(context, link);
#ifdef _WIN32
    if (context.options.debugInfo) link.push_back("-Wl,/debug:dwarf");
#endif
    if (context.options.freestanding) {
        link.push_back("-nostdlib");
#ifdef _WIN32
        link.insert(link.end(), {"-Wl,/entry:" + context.options.entryPoint, "-Wl,/subsystem:console", "-Wl,/nodefaultlib"});
#else
        link.insert(link.end(), {"-static", "-Xlinker", "-e", "-Xlinker", context.options.entryPoint});
        if (context.options.flatImage()) link.insert(link.end(), {"-no-pie", "-Xlinker", "--build-id=none"});
        if (!context.options.linkerScript.empty())
            link.insert(link.end(), {"-Xlinker", "-T", "-Xlinker", context.options.linkerScript.u8string()});
#endif
    }
    if (!options.freestanding && options.effectivePIE() != "Auto") {
        const bool pie = options.effectivePIE() == "On";
#ifdef _WIN32
        link.push_back(pie ? "-Wl,/dynamicbase" : "-Wl,/dynamicbase:no");
#else
        link.push_back(pie ? "-pie" : "-no-pie");
#endif
    }
    linkMapOptions(context, link);
    eliminationOptions(context, link);
    link.insert(link.end(), {"-o", executable.u8string()});
    return runNativeLink(context, link);
}

int emitExecutable(const CompilationContext& context, const fs::path& object) {
    const auto artifact = context.work / "Linked" /
        (context.options.flatImage() ? fs::path("Startup.elf") : context.output.filename());
    fs::create_directory(artifact.parent_path());
    auto status = linkExecutable(context, object, artifact);
    const auto pie = context.options.effectivePIE();
    if (!status) status = checkNativeArtifact(context, artifact, context.options.freestanding ? "Freestanding" :
                                             pie == "On" ? "ExecutablePIE" : pie == "Off" ? "ExecutableFixed" : "Executable");
    auto result = artifact;
    if (!status && context.options.flatImage()) {
        result = artifact.parent_path() / context.output.filename();
        status = execute({"llvm-objcopy", "-O", "binary", artifact.u8string(), result.u8string()});
    }
    if (!status) {
        copyLinkMap(context);
        fs::copy_file(result, context.output, fs::copy_options::overwrite_existing);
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
    appendWholeArchives(context, link);
    for (const auto& library : context.nativeLibraries) link.push_back(library.u8string());
    platformLinkerOptions(context, link);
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
    link.push_back("-Wl,/export:" ROBIX_NATIVE_RUNTIME_SYMBOL_NAME);
    const auto importLibrary = context.work / fs::u8path(context.output.stem().u8string() + ".Import.lib");
    link.push_back("-Wl,/implib:" + importLibrary.u8string());
    if (context.options.debugInfo) link.push_back("-Wl,/debug:dwarf");
#else
    link.insert(link.end(), {"-Wl,-z,defs", "-Xlinker", "-soname", "-Xlinker", context.output.filename().u8string()});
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
