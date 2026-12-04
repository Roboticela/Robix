#ifndef ROBIX_INTERPRETER_EXECUTION_STATE_H
#define ROBIX_INTERPRETER_EXECUTION_STATE_H

#include "ExitCode.h"
#include "Terminal.h"
#include "ToolSupport.h"
#include <charconv>

namespace robix::driver {
struct InterpreterExecutionState {
    bool structuredRuntime, typedExit, reportExit, machineExit, timeExit, capture;

    InterpreterExecutionState(const std::string& input, const Terminal& terminal,
                              const fs::path& output, int exitReport, bool requestedTiming, bool debug) {
        structuredRuntime = input.find("\ndeclare void @rx_RobixFatal(") != std::string::npos;
        const std::string marker = "\n; robix.exit.settings ";
        const auto position = input.find(marker);
        typedExit = position != std::string::npos;
        unsigned settings = RobixExitAuto;
        if (typedExit)
            std::from_chars(input.data() + position + marker.size(), input.data() + input.size(), settings);
        const auto mode = exitReport < 0 ? settings & RobixExitModeMask : static_cast<unsigned>(exitReport);
        reportExit = typedExit && (mode == RobixExitAlways ||
                     (mode == RobixExitAuto && !terminal.json() && terminal.consoleOutput()));
        machineExit = reportExit && terminal.json();
        timeExit = reportExit && (requestedTiming || (settings & RobixExitTime));
        capture = machineExit || (structuredRuntime && (terminal.json() || !output.empty() || debug));
    }
};
}

#endif
