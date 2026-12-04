#include "CompilerDriver.h"
#include "EntryArguments.h"

static int run(int argc, char** argv) {
    return robix::toolMain(argc, argv, "RobixNativeTool=Robixc", {robix::driver::compileNative, nullptr, nullptr,
                                      robix::driver::parseCompilerOption, robix::driver::validateCompilerOptions, true});
}

ROBIX_ENTRY(run)
