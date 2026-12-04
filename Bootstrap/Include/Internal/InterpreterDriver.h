#ifndef ROBIX_INTERPRETER_DRIVER_H
#define ROBIX_INTERPRETER_DRIVER_H

#include "ToolDriver.h"
#include <optional>

namespace robix::driver {
int interpret(const fs::path& base, const fs::path& work, const fs::path& ir, bool debug,
              const Terminal& terminal, const fs::path& output = {},
              int exitReport = -1, bool exitTime = false, const Arguments& programArguments = {});
int interpretFile(const fs::path& base, const fs::path& work, const fs::path& ir,
                  const fs::path& source, const Options& options, const Terminal& terminal,
                  const std::vector<fs::path>& nativeLibraries = {});
int repl(const fs::path& base, Options options, Terminal& terminal);
std::optional<int> managedInterpreterCommand(int argc, char** argv);
}

#endif
