#include "Diagnostic.h"
#include "NativeSymbols.h"
#include "NativeLibraryPaths.h"
#include "ExitCode.h"
#include "Terminal.h"
#include "ToolDriver.h"
#include "ToolchainLayout.h"
#include "VerifiedFrontend.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace robix::driver;

int robix::toolMain(int argc, char** argv, const char* identity, const ToolActions& actions) {
    const bool compiler = actions.compile != nullptr;
    const auto label = identity + sizeof("RobixNativeTool=") - 1;
    Options options;
    options.warnRawExit = actions.warnRawExit;
    try {
        if (compiler && argc > 1 && std::string_view(argv[1]) == "--Demangle") {
            if (argc < 3) throw std::runtime_error("--Demangle requires at least one symbol");
            for (int index = 2; index < argc; ++index)
                std::cout << nativeSymbol::demangle(argv[index]) << '\n';
            return 0;
        }
        for (int index = 1; index < argc; ++index) {
            const std::string argument = argv[index];
            if (!compiler && argument == "--") {
                while (++index < argc) options.programArguments.emplace_back(argv[index]);
                break;
            }
            auto parameter = [&]() {
                if (++index >= argc) throw std::runtime_error(argument + " requires a value");
                return std::string(argv[index]);
            };
            if (argument == "--Help" || argument == "--help") {
                std::cout << (compiler ? "Robixc source.rx [output] [--Verify] [--Emit Executable|Object|IR|Bitcode|Assembly|Static|Shared]\n" :
                                       "Robix [source.rx] [--Verify] [--Debug] [-- application-arguments]\n")
                          << "Common flags: --Script --StrictGrowth --StackBudget bytes --MemoryReport --Color Auto|Always|Never --Json --Version\n"
                          << "Exit reporting: --ExitReport Auto|Always|Never --ExitTime\n";
                std::cout << "Package options: --PackageRoot directory --TrustPackage qualified.name\n";
                std::cout << "Allocation options: --Allocator System|None|External\n";
                if (compiler) std::cout << "Native options: --Target name-or-triple --Cpu Generic|Native|name --Features list\n"
                                        << "Profiles: --Profile Development|Debug|Release|MinSize\n"
                                        << "Linking: --Linker Default|LLD|System --StartupObject path --WholeArchive path --LinkerScript path\n"
                                        << "Runtime: --Runtime Hosted|Freestanding --Freestanding --EntryPoint symbol\n"
                                        << "Diagnostics: --DebugInfo --LinkMap --RawExitWarning On|Off --Demangle symbol\n";
                else std::cout << "Managed commands: Test, Assembly, Package, New, Task\n";
                return 0;
            }
            if (argument == "--Color") options.color = parameter();
            else if (argument == "--ExitReport") {
                const auto mode = parameter();
                if (mode == "Auto") options.exitReport = RobixExitAuto;
                else if (mode == "Always") options.exitReport = RobixExitAlways;
                else if (mode == "Never") options.exitReport = RobixExitNever;
                else throw std::runtime_error("ExitReport must be Auto, Always or Never");
            }
            else if (argument == "--ExitTime") options.exitTime = true;
            else if (argument == "--TrustPackage") options.trustedPackages.push_back(parameter());
            else if (argument == "--PackageRoot") options.packages = fs::u8path(parameter());
            else if (argument == "--Allocator") options.allocator = parameter();
            else if (argument == "--Json") options.json = true;
            else if (argument == "--Version") options.version = true;
            else if (argument == "--Verify") options.verify = true;
            else if (argument == "--Script") options.script = true;
            else if (argument == "--MemoryReport") options.report = true;
            else if (argument == "--StrictGrowth") options.strict = true;
            else if (argument == "--StackBudget") options.budget = parameter();
            else if (argument == "--LibraryDirectory") {
                const auto directory = fs::absolute(fs::u8path(parameter()));
                if (!fs::is_directory(directory))
                    throw std::runtime_error("missing LibraryDirectory " + directory.u8string());
                options.libraryDirectories.push_back(directory);
            }
            else if (!compiler && argument == "--Debug") options.debug = true;
            else if (!compiler && argument == "--RunIR") options.runIR = true;
            else if (!compiler && argument == "--TrustIR") options.trustIR = true;
            else if (actions.parseOption && actions.parseOption(options, argument, parameter)) continue;
            else if (argument.rfind("--", 0) == 0)
                throw std::runtime_error("unknown option " + argument.substr(0, argument.find('=')));
            else options.positional.push_back(argument);
        }
        if (options.color != "Auto" && options.color != "Always" && options.color != "Never")
            throw std::runtime_error("Color must be Auto, Always or Never");
        if (!options.runtime.empty() && options.runtime != "Hosted" && options.runtime != "Freestanding")
            throw std::runtime_error("Runtime must be Hosted or Freestanding");
        if (options.freestanding && options.runtime == "Hosted")
            throw std::runtime_error("Hosted Runtime conflicts with Freestanding");
        options.freestanding = options.freestanding || options.runtime == "Freestanding";
        if (!options.allocator.empty() && options.allocator != "System" && options.allocator != "None" && options.allocator != "External")
            throw std::runtime_error("Allocator must be System, None or External");
        if (options.freestanding && options.allocator == "System")
            throw std::runtime_error("System Allocator requires a Hosted Runtime");
        robix::Terminal terminal(options.color, options.json);
        const auto base = toolDirectory(argv[0]);
        const auto processPlatform = robix::hostFolder();
        if (!options.version && (std::string_view(hostArchitecture()) != ROBIX_HOST_ARCHITECTURE ||
            (processPlatform != "WindowsX64" && processPlatform != "WindowsARM64" &&
             processPlatform != "LinuxX64" && processPlatform != "LinuxARM64")))
            throw PlatformError("Host001", std::string("unsupported host ") + ROBIX_HOST_SYSTEM + "/" +
                                hostArchitecture() + " with " + ROBIX_HOST_ARCHITECTURE + " process architecture");
        validateInstallation(base);
        if (options.version) { terminal.banner(label, platformName()); return 0; }
        if (!compiler && options.positional.empty() && !options.verify && !options.script && !options.runIR)
            return actions.repl(base, options, terminal);
        if (options.positional.empty() || options.positional.size() > (compiler && !options.verify ? 2u : 1u))
            throw std::runtime_error("expected a source file and, for compilation, an optional output");
        const auto source = fs::u8path(options.positional.front());
        Workspace work;
        const auto ir = work.directory / "Module.ll";
        if (options.runIR) {
            if (!options.trustIR) throw std::runtime_error("RunIR requires --TrustIR for reviewed LLVM IR");
            if (source.extension() != ".ll" || options.verify || options.script || options.strict ||
                options.report || !options.budget.empty() || !options.trustedPackages.empty() || !options.packages.empty() ||
                !options.allocator.empty())
                throw std::runtime_error("RunIR requires preverified .ll input and execution options only");
            if (!fs::is_regular_file(source))
                throw std::runtime_error("RunIR requires a regular .ll input file");
            return actions.interpret(base, work.directory, source, source, options, terminal, {});
        }
        if (options.trustIR) throw std::runtime_error("TrustIR requires --RunIR");
        if (actions.validate) actions.validate(options);
        const auto filename = source.filename().u8string();
        if (compiler && !options.verify && filename.size() > 8 &&
            filename.compare(filename.size() - 8, 8, ".test.rx") == 0) {
            terminal.diagnostic({robix::Severity::Error, label, "Unit003",
                                 "use the test runner for .test.rx sources; tests are excluded from production artifacts",
                                 "Test source cannot be compiled as an artifact"});
            return 1;
        }
        if (options.freestanding && options.executableOutput() && !options.verify && options.entryPoint.empty())
            throw std::runtime_error("freestanding executable output requires --EntryPoint");
        auto status = generate(base, source, ir, options,
            options.verify || options.emit == "Object" || options.emit == "Static" || options.emit == "Shared" || options.freestanding, &terminal);
        if (status) return status;
        if (options.verify || compiler) {
            status = verifyLLVM(ir, terminal, label);
            if (options.verify || status) return status;
        }
        const std::string nativeLibraryPrefix = "; robix.native.library ";
        const auto module = read(ir);
        std::vector<fs::path> nativeLibraries;
        std::istringstream lines(module);
        for (std::string line; std::getline(lines, line); ) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind(nativeLibraryPrefix, 0) != 0) continue;
            const auto name = line.substr(nativeLibraryPrefix.size());
            const fs::path file(name);
            if (file != file.filename() || (file.extension() != ".a" && file.extension() != ".lib"))
                throw std::runtime_error("invalid native archive in generated IR");
            const auto found = robix::findNativeArchive(source, file,
                options.bareMetal() ? options.target : robix::hostFolder(), options.libraryDirectories);
            if (found.empty()) throw std::runtime_error("native archive is unavailable: " + name);
            nativeLibraries.push_back(found);
        }
        if (!compiler) return actions.interpret(base, work.directory, ir, source, options, terminal, nativeLibraries);

        return actions.compile(base, work.directory, source, ir, options, nativeLibraries);
    } catch (const PlatformError& error) {
        robix::Terminal(options.color, options.json).diagnostic(
            {robix::Severity::Error, label, error.code, error.what(), "Unsupported platform"});
        return 1;
    } catch (const std::exception& error) {
        robix::Terminal(options.color, options.json).diagnostic(
            {robix::Severity::Error, label, "Tool001", error.what(), "Tool invocation failed"});
        return 1;
    }
}
