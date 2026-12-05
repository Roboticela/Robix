#ifndef ROBIX_EXIT_CODE_H
#define ROBIX_EXIT_CODE_H

#include <stdint.h>

typedef struct RobixExitCode {
    uint32_t code;
    const char *name;
    const char *message;
} RobixExitCode;

enum {
    RobixExitAuto = 0, RobixExitAlways = 1, RobixExitNever = 2,
    RobixExitModeMask = 3, RobixExitTime = 4, RobixExitColorAlways = 8, RobixExitColorNever = 16,
    RobixExitFirstCustom = 16, RobixExitLastPortable = 125,
    RobixUnhandledExceptionStatus = 6
};

#endif
