#include "InterpreterDriver.h"
#include "EntryArguments.h"

static int run(int argc, char** argv) {
    if (const auto status = robix::driver::managedInterpreterCommand(argc, argv)) return *status;
    return robix::toolMain(argc, argv, "RobixNativeTool=Robix", {nullptr, robix::driver::interpretFile, robix::driver::repl});
}

ROBIX_ENTRY(run)
