#ifndef ROBIX_COMPILER_DRIVER_H
#define ROBIX_COMPILER_DRIVER_H

#include "ToolDriver.h"

namespace robix::driver {
bool parseCompilerOption(Options& options, const std::string& argument, const Parameter& parameter);
void validateCompilerOptions(Options& options);
int compileNative(const fs::path& base, const fs::path& work, const fs::path& source,
                  const fs::path& ir, const Options& options, const std::vector<fs::path>& nativeLibraries);
}

#endif
