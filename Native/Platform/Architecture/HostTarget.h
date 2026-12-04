#ifndef ROBIX_HOST_TARGET_H
#define ROBIX_HOST_TARGET_H

#if defined(_WIN32)
#define ROBIX_HOST_SYSTEM "Windows"
#elif defined(__linux__)
#define ROBIX_HOST_SYSTEM "Linux"
#elif defined(__APPLE__)
#define ROBIX_HOST_SYSTEM "macOS"
#else
#define ROBIX_HOST_SYSTEM "Native"
#endif

#if defined(_M_X64) || defined(__x86_64__)
#define ROBIX_TARGET_POINTER_BITS 64
#define ROBIX_C_BOOL_ZERO_EXTEND 1
#define ROBIX_HOST_ARCHITECTURE "X64"
#define ROBIX_HOST_DISPLAY_ARCH " x86-64"
#elif defined(_M_ARM64) || defined(__aarch64__)
#define ROBIX_TARGET_POINTER_BITS 64
#define ROBIX_C_BOOL_ZERO_EXTEND 0
#define ROBIX_HOST_ARCHITECTURE "ARM64"
#define ROBIX_HOST_DISPLAY_ARCH " ARM64"
#else
#define ROBIX_TARGET_POINTER_BITS 0
#define ROBIX_C_BOOL_ZERO_EXTEND 0
#define ROBIX_HOST_ARCHITECTURE "Unknown"
#define ROBIX_HOST_DISPLAY_ARCH ""
#endif

#define ROBIX_HOST_FOLDER ROBIX_HOST_SYSTEM ROBIX_HOST_ARCHITECTURE

#ifdef __cplusplus
namespace robix::driver {
const char* hostArchitecture();
}
#endif

#endif
