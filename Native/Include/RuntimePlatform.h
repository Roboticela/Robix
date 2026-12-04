#ifndef ROBIX_RUNTIME_PLATFORM_H
#define ROBIX_RUNTIME_PLATFORM_H

#if defined(_WIN32)
#include "Windows/Runtime.h"
#elif defined(__unix__) || defined(__APPLE__)
#include "Linux/Runtime.h"
#else
#error Unsupported Robix host runtime
#endif

#endif
