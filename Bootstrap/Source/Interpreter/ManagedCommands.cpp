#include "InterpreterDriver.h"
#include "ToolchainLayout.h"
#include <stdexcept>

namespace robix::driver {
static fs::path managedBuildScript(const fs::path& base) {
    const auto installation = robix::installationRoot(base);
    if (!installation.empty()) return installation / "Shared/Toolchain/Build.py";
    for (auto directory : {base, fs::current_path()}) {
        for (;;) {
            const auto candidate = directory / "Bootstrap/Build.py";
            if (fs::is_regular_file(candidate) && fs::is_directory(directory / "Source")) return candidate;
            const auto parent = directory.parent_path();
            if (parent == directory || parent.empty()) break;
            directory = parent;
        }
    }
    throw std::runtime_error("managed commands require a Robix installation or development checkout");
}

std::optional<int> managedInterpreterCommand(int argc, char** argv) {
    if (argc < 2) return {};
    const std::string operation = argv[1];
    std::string command;
    int firstArgument = 2;
    if (operation == "Test") command = "test";
    else if (operation == "Assembly") command = "run-assembly";
    else if (operation == "Package") {
        if (argc > 2) {
            const std::string action = argv[2];
            if (action == "List") command = "packages";
            if (action == "Restore") command = "restore";
            if (action == "Install") command = "install";
            if (action == "Publish") command = "publish";
            if (action == "Usage") command = "package-usage";
            firstArgument = 3;
        }
    }
    else if (operation == "New") command = "new";
    else if (operation == "Task") command = "task";
    else return {};
    try {
        if (command.empty()) throw std::runtime_error("Package requires List, Restore, Install, Publish or Usage");
        const auto base = toolDirectory(argv[0]);
        validateInstallation(base);
        const auto installation = robix::installationRoot(base);
        const auto directory = installation.empty() ? base : installation;
        Arguments arguments{
#ifdef _WIN32
            "python",
#else
            "python3",
#endif
            "-B", managedBuildScript(base).u8string(), "--BuildDir", directory.u8string(), command};
        for (int index = firstArgument; index < argc; ++index) arguments.emplace_back(argv[index]);
        return execute(arguments);
    } catch (const std::exception& error) {
        Terminal("Never", false).diagnostic({Severity::Error, "Robix", "Tool001",
                                             error.what(), "Managed command failed"});
        return 1;
    }
}
}
