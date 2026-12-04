#ifndef ROBIX_NATIVE_ABI_H
#define ROBIX_NATIVE_ABI_H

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
