#ifndef ROBIX_NATIVE_LLVM_H
#define ROBIX_NATIVE_LLVM_H

#include "NativeAbi.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { RobixLLVMUnoptimized, RobixLLVMDefault, RobixLLVMAggressive };

/* Paths are borrowed for this call. A null destination verifies IR only.
   Diagnostics go to stderr. Returns zero on success, one on failure. */
int ROBIX_NATIVE_CALL rx_llvm_object(const char *input_path, const char *destination,
                                   int optimization, int host_cpu);

#ifdef __cplusplus
}
#endif

#endif
