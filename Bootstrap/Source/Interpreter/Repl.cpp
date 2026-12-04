#include "InterpreterDriver.h"
#include <map>
#include <sstream>

using namespace robix::driver;

#include "Repl.h"

namespace robix::driver {

int repl(const fs::path& base, Options options, robix::Terminal& terminal) {
    Workspace work;
    options.interactiveSource = true;
    if (options.packages.empty()) options.packages = fs::current_path() / "Packages";
    return InteractiveSession(base, work.directory, options, terminal).run();
}

} // namespace robix::driver
