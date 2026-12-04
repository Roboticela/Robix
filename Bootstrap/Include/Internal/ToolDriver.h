#ifndef ROBIX_TOOL_DRIVER_H
#define ROBIX_TOOL_DRIVER_H

#include "VerifiedFrontend.h"
#include <functional>

namespace robix::driver {
using Parameter = std::function<std::string()>;
}

namespace robix {
struct ToolActions {
    using Path = driver::fs::path;
    using Libraries = std::vector<Path>;

    int (*compile)(const Path& base, const Path& work, const Path& source, const Path& ir,
                   const driver::Options&, const Libraries&) = nullptr;
    int (*interpret)(const Path& base, const Path& work, const Path& ir, const Path& source,
                     const driver::Options&, const Terminal&, const Libraries&) = nullptr;
    int (*repl)(const driver::fs::path&, driver::Options, Terminal&) = nullptr;
    bool (*parseOption)(driver::Options&, const std::string&, const driver::Parameter&) = nullptr;
    void (*validate)(driver::Options&) = nullptr;
    bool warnRawExit = false;
};
int toolMain(int argc, char** argv, const char* identity, const ToolActions& actions);
}

#endif
