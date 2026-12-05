#include "VerifiedFrontend.h"
#include "ExitCode.h"
#include "ToolchainLayout.h"
#include <sstream>

namespace robix::driver {
int prepareLLVM(const fs::path& base, const fs::path& source, const fs::path& destination,
                const Terminal* terminal, const char* label, const std::string& cpu, const std::string& features,
                const std::string& target) {
    Arguments command{tool(base, "EmitObject"), "--Prepare", source.u8string(), destination.u8string(),
                      "--Target", target.empty() ? robix::nativeTargetTriple() : target};
    if (cpu != "Generic" || !features.empty())
        command.insert(command.end(), {"--Cpu", cpu, "--Features", features});
    if (!terminal) return execute(command);
    const auto errors = destination.parent_path() / "TargetDiagnostics.txt";
    const auto status = execute(command, errors);
    if (status) {
        std::istringstream messages(read(errors));
        for (std::string line; std::getline(messages, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("Target002: ", 0) == 0 || line.rfind("Target003: ", 0) == 0 || line.rfind("Target004: ", 0) == 0)
                terminal->diagnostic({Severity::Error, label, line.substr(0, 9), line.substr(11),
                                      "Incompatible LLVM target"});
            else terminal->diagnostic(line, true);
        }
    }
    return status;
}

int verifyLLVM(const fs::path& ir, const Terminal& terminal, const char* label, bool generated, const fs::path& scratch) {
    const auto errors = (scratch.empty() ? ir.parent_path() : scratch) / "VerifierDiagnostics.txt";
    const auto status = execute({"opt", "-passes=verify", "-disable-output", ir.u8string()}, errors);
    if (status && generated) {
        terminal.diagnostic({Severity::Fatal, label, "Internal003",
                             "LLVM rejected compiler-generated IR", "IR verification failed"});
    } else if (status) {
        std::istringstream messages(read(errors));
        for (std::string line; std::getline(messages, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            terminal.diagnostic(line, true);
        }
    }
    return status;
}
int generate(const fs::path& base, const fs::path& source, const fs::path& ir,
                    const Options& options, bool library,
                    const robix::Terminal* terminal, std::string* inspection,
                    const std::string& inspectedBinding) {
    Arguments command{tool(base, "Seed")};
    if (library) command.push_back("--Library");
    if (options.script) command.push_back("--Script");
    if (options.freestanding) command.push_back("--Freestanding");
    if (options.bareMetal()) command.insert(command.end(), {"--AbiTarget", options.target});
    if (!options.allocator.empty()) {
        command.push_back("--AllocatorMode");
        command.push_back(options.allocator);
    }
    if (options.report) command.push_back("--MemoryReport");
    if (options.strict) command.push_back("--StrictGrowth");
    if (!options.budget.empty()) {
        command.push_back("--StackBudget");
        command.push_back(options.budget);
    }
    if (!options.packages.empty()) {
        command.push_back("--PackageRoot");
        command.push_back(options.packages.u8string());
    }
    if (options.interactiveSource) command.push_back("--InteractiveSource");
    if (inspection) {
        command.push_back("--InspectSession");
        command.push_back(inspectedBinding);
    }
    if (terminal) command.push_back("--DiagnosticRecords");
    if (terminal && !library && !options.verify && options.emit == "Executable")
        command.push_back("--RuntimeDiagnostics");
    if (options.warnRawExit) command.push_back("--WarnRawExit");
    if (options.debugInfo) command.push_back("--DebugInfo");
    const unsigned exitSettings = (options.exitReport < 0 ? RobixExitAuto : options.exitReport) |
        (options.exitTime ? RobixExitTime : 0) |
        (options.color == "Always" ? RobixExitColorAlways : options.color == "Never" ? RobixExitColorNever : 0);
    if (exitSettings) {
        command.push_back("--ExitSettings");
        command.push_back(std::to_string(exitSettings));
    }
    for (const auto& name : options.trustedPackages) {
        command.push_back("--TrustPackage");
        command.push_back(name);
    }
    for (const auto& directory : options.libraryDirectories)
        command.insert(command.end(), {"--LibraryDirectory", directory.u8string()});
    command.push_back(source.u8string());
    const auto raw = fs::u8path(ir.u8string() + ".raw.ll");
    command.push_back(raw.u8string());
    if (!terminal) {
        const auto status = execute(command);
        return status ? status : prepareLLVM(base, raw, ir, nullptr, "LLVM", options.cpu, options.features, options.target);
    }
    const auto messages = ir.parent_path() / "Diagnostics.txt";
    const auto status = execute(command, messages);
    std::istringstream input(read(messages));
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (inspection && line.rfind("SessionType ", 0) == 0) *inspection = line.substr(12);
        else terminal->diagnostic(line);
    }
    return status ? status : prepareLLVM(base, raw, ir, terminal, "LLVM", options.cpu, options.features, options.target);
}
}
