#ifndef ROBIX_NATIVE_ABI_H
#define ROBIX_NATIVE_ABI_H

#define ROBIX_NATIVE_RUNTIME_ABI 1
#define ROBIX_NATIVE_RUNTIME_SYMBOL rx_RobixRuntimeAbiV1
#define ROBIX_NATIVE_RUNTIME_SYMBOL_NAME "rx_RobixRuntimeAbiV1"

#if defined(_MSC_VER)
#define ROBIX_NATIVE_CALL __cdecl
#else
#define ROBIX_NATIVE_CALL
#endif

#if defined(__cplusplus)
#define ROBIX_NATIVE_NORETURN [[noreturn]]
#else
#define ROBIX_NATIVE_NORETURN _Noreturn
#endif

#endif
