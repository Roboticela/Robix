#ifndef ROBIX_CORE_EXIT_CODES_H
#define ROBIX_CORE_EXIT_CODES_H

#include "ExitCode.h"

namespace robix {
inline constexpr RobixExitCode coreExitCodes[] = {
    {0, "Success", "Application completed successfully."},
    {1, "Failure", "Application failed."},
    {2, "InvalidArgument", "An application argument is invalid."},
    {3, "VerificationFailure", "Verification failed."},
    {4, "InputOutputFailure", "An input or output operation failed."},
    {5, "MemoryViolation", "A memory safety check failed."},
    {6, "InternalFailure", "An internal failure prevented completion."}
};
}

#endif
