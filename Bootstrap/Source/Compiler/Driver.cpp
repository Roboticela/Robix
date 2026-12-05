#include "CompilerDriver.h"
#include "CompilerNative.h"
#include "ToolchainLayout.h"
#include <regex>
#include <stdexcept>

namespace robix::driver {
static fs::path outputPath(const fs::path& base, const fs::path& source, const Options& options) {
    const auto suffix = options.emit == "Raw" ? ".bin" : options.emit == "Image" ? ".img" :
                        options.bareMetal() && options.emit == "Executable" ? ".elf" :
                        options.bareMetal() && options.emit == "Object" ? ".o" :
                        options.bareMetal() && options.emit == "Static" ? ".a" :
                        options.emit == "IR" ? ".ll" : options.emit == "Bitcode" ? ".bc" :
                        options.emit == "Assembly" ? ".s" :
#ifdef _WIN32
                        options.emit == "Object" ? ".obj" : options.emit == "Static" ? ".lib" :
                        options.emit == "Shared" ? ".dll" : ".exe";
#else
                        options.emit == "Object" ? ".o" : options.emit == "Static" ? ".a" :
                        options.emit == "Shared" ? ".so" : options.freestanding ? ".elf" : "";
#endif
    const auto root = fs::canonical(fs::absolute(source).parent_path());
    const auto stem = source.stem().u8string();
    auto area = root / "Build" / fs::u8path(stem) / (options.bareMetal() ? options.target : robix::hostFolder());
    if (options.profile != "Development") area /= fs::path("Profiles") / options.profile;
    auto bucket = area;
    if (options.emit == "Object") bucket /= "Objects";
    if (options.emit == "IR" || options.emit == "Bitcode") bucket /= "LLVM";
    if (options.emit == "Assembly") bucket /= "Assembly";
    if (options.flatImage()) bucket /= "Images";
    if (options.emit == "Static") bucket /= fs::path("Libraries") / "Static";
    if (options.emit == "Shared") bucket /= fs::path("Libraries") / "Shared";
    fs::path output = options.positional.size() == 2 ? fs::u8path(options.positional[1]) : bucket / fs::u8path(stem + suffix);
    const auto resolvedOutput = fs::weakly_canonical(fs::absolute(output));
    if (robix::insideInstallationLibrary(fs::absolute(output)) || robix::insideInstallationLibrary(resolvedOutput))
        throw std::runtime_error("write project output outside the Robix installation");
    const auto installation = robix::installationRoot(base);
    if (!installation.empty()) {
        const auto relative = resolvedOutput.lexically_relative(fs::canonical(installation));
        if (!relative.empty() && *relative.begin() != "..")
            throw std::runtime_error("write project output outside the Robix installation");
    }
    if (options.positional.size() == 1) {
        if (fs::weakly_canonical(bucket) != bucket ||
            (stem == "Bootstrap" && fs::is_regular_file(root / "Bootstrap/Build.py")) ||
            stem == "Cache" || stem == "Reports" || stem == "Tests")
            throw std::runtime_error("invalid generated Build directory");
        fs::create_directories(bucket);
        const auto marker = area / ".RobixBuild";
        if (fs::is_symlink(marker) || (fs::exists(marker) && read(marker) != "Robix generated output 1\n"))
            throw std::runtime_error("invalid generated build marker");
        if (!fs::exists(marker)) write(marker, "Robix generated output 1\n");
    }
    const auto extension = output.extension().u8string();
    if ((options.emit == "Raw" && extension != ".bin") || (options.emit == "Image" && extension != ".img") ||
        (options.emit == "IR" && extension != ".ll") ||
        (options.emit == "Bitcode" && extension != ".bc") ||
        (options.emit == "Assembly" && extension != ".s" && extension != ".asm") ||
        (options.emit == "Object" && extension != ".o" && extension != ".obj") ||
        (options.emit == "Static" && extension != ".lib" && extension != ".a") ||
#ifdef _WIN32
        (options.emit == "Shared" && extension != ".dll") ||
#else
        (options.emit == "Shared" && !std::regex_search(output.filename().u8string(),
            std::regex(R"(\.so(\.(0|[1-9][0-9]*))*$)"))) ||
#endif
        (options.emit == "Executable" && extension != "" && extension != ".exe" &&
         extension != ".out" && extension != ".elf"))
        throw std::runtime_error("output extension does not match the selected format");
    std::vector<fs::path> outputs{output};
    if (options.linkMap) outputs.push_back(fs::u8path(output.u8string() + ".map"));
#ifdef _WIN32
    if (options.emit == "Shared") outputs.push_back(output.parent_path() / fs::u8path(output.stem().u8string() + ".Import.lib"));
#endif
    for (const auto& path : outputs)
        if (fs::is_symlink(path) || (fs::exists(path) && fs::hard_link_count(path) > 1))
            throw std::runtime_error("refusing to overwrite linked output");
    return output;
}

int compileNative(const fs::path& base, const fs::path& work, const fs::path& source,
                  const fs::path& ir, const Options& options, const std::vector<fs::path>& nativeLibraries) {
    CompilationContext context{base, work, options, nativeLibraries, ir, outputPath(base, source, options)};
    const auto& output = context.output;
    int status;
    if (options.emit == "IR") { writeLLVM(context); return 0; }
    if (options.emit == "Bitcode" || options.emit == "Assembly") {
        const auto file = work / ("Output" + output.extension().u8string());
        status = options.emit == "Bitcode" ? execute({"llvm-as", ir.u8string(), "-o", file.u8string()}) :
                                             emitObject(context, file, true);
        if (!status) fs::copy_file(file, output, fs::copy_options::overwrite_existing);
        return status;
    }
    status = optimizeLLVM(context);
    if (status) return status;
    for (const auto& library : nativeLibraries) {
        status = checkNativeArtifact(context, library, "Link");
        if (status) return status;
    }
    for (const auto& startup : options.startupObjects) {
        status = checkNativeArtifact(context, startup, "Object");
        if (status) return status;
    }
    for (const auto& archive : options.wholeArchives) {
        status = checkNativeArtifact(context, archive, "Static");
        if (status) return status;
    }
    const auto obj = work / "Module.o";
    status = emitObject(context, obj);
    if (status) return status;
    status = checkNativeArtifact(context, obj, "Object");
    if (status) return status;
    if (options.emit == "Object") {
        fs::copy_file(obj, output, fs::copy_options::overwrite_existing);
        return 0;
    }
    if (options.emit == "Static") return emitStaticLibrary(context, obj);
    if (options.emit == "Shared") return emitSharedLibrary(context, obj);
    return emitExecutable(context, obj);
}
} // namespace robix::driver
