#include "InterpreterDriver.h"
#include <stdexcept>

namespace robix::driver {
int interpretFile(const fs::path& base, const fs::path& work, const fs::path& ir,
                  const fs::path& source, const Options& options, const Terminal& terminal,
                  const std::vector<fs::path>& nativeLibraries) {
    if (!nativeLibraries.empty()) throw std::runtime_error("NativeLibrary archives require compiled execution");
    if (options.debug && !options.runIR) {
        Diagnostic issue{Severity::Information, source.u8string(), "Interpreter002",
                         "executing verified source with runtime trace locations", "Source debugging"};
        issue.span.file = source.u8string();
        terminal.diagnostic(issue);
    }
    return interpret(base, work, ir, options.debug, terminal, {}, options.exitReport, options.exitTime,
                     options.programArguments);
}
}
