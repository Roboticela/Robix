#ifndef ROBIX_NATIVE_LLVM_H
#define ROBIX_NATIVE_LLVM_H

#include "NativeAbi.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { RobixLLVMUnoptimized, RobixLLVMDefault, RobixLLVMAggressive };
enum { RobixLLVMPIC, RobixLLVMStatic };
enum { RobixLLVMDefaultCode, RobixLLVMSmallCode, RobixLLVMLargeCode };
enum { RobixLLVMVerify, RobixLLVMPrepare, RobixLLVMEmit, RobixLLVMAssembly, RobixLLVMLayout,
       RobixLLVMInterpreter, RobixLLVMAbiInfo };

typedef struct {
    const char *triple;
    int optimization;
    int host_cpu;
    int relocation;
    int code_model;
    const char *cpu;
    const char *processor_features;
    int function_sections;
} RobixLLVMOptions;

/* Options and paths are borrowed. Each call owns its machine, context and layout. */
int ROBIX_NATIVE_CALL rx_llvm_target_info(const RobixLLVMOptions *options);
int ROBIX_NATIVE_CALL rx_llvm_artifact(const char *path, const char *target, const char *kind);
int ROBIX_NATIVE_CALL rx_llvm_module(const char *input_path, const char *destination,
                                   const RobixLLVMOptions *options, int operation);

/* Paths are borrowed for this call. A null destination verifies IR only.
   Diagnostics go to stderr. Returns zero on success, one on failure. */
int ROBIX_NATIVE_CALL rx_llvm_object(const char *input_path, const char *destination,
                                   int optimization, int host_cpu);

#ifdef __cplusplus
}
#endif

#endif
