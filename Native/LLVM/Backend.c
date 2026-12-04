#include "NativeLLVM.h"
#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/IRReader.h>
#include <llvm-c/TargetMachine.h>
#include <stdio.h>

int rx_llvm_object(const char *input_path, const char *destination, int optimization, int host_cpu) {
    if (!input_path || optimization < RobixLLVMUnoptimized || optimization > RobixLLVMAggressive) return 1;
    const LLVMCodeGenOptLevel levels[] = {
        LLVMCodeGenLevelNone, LLVMCodeGenLevelDefault, LLVMCodeGenLevelAggressive
    };
    LLVMContextRef context = LLVMContextCreate();
    LLVMMemoryBufferRef input;
    LLVMModuleRef module = NULL;
    LLVMTargetMachineRef machine = NULL;
    LLVMTargetDataRef layout = NULL;
    LLVMTargetRef target;
    char *error = NULL, *triple = NULL, *cpu = NULL, *features = NULL;
    int status = 1;

    // LLVMParseIRInContext consumes the input buffer, including on failure.
    if (LLVMCreateMemoryBufferWithContentsOfFile(input_path, &input, &error) ||
        LLVMParseIRInContext(context, input, &module, &error) ||
        LLVMVerifyModule(module, LLVMReturnStatusAction, &error)) goto done;
    LLVMDisposeMessage(error);
    error = NULL;
    if (!destination) {
        status = 0;
        goto done;
    }
    if (LLVMInitializeNativeTarget() || LLVMInitializeNativeAsmPrinter() ||
        LLVMInitializeNativeAsmParser()) goto done;
    triple = LLVMGetDefaultTargetTriple();
    if (LLVMGetTargetFromTriple(triple, &target, &error)) goto done;
    cpu = host_cpu ? LLVMGetHostCPUName() : NULL;
    features = host_cpu ? LLVMGetHostCPUFeatures() : NULL;
    machine = LLVMCreateTargetMachine(target, triple, cpu ? cpu : "generic", features ? features : "",
                                      levels[optimization], LLVMRelocPIC, LLVMCodeModelDefault);
    if (!machine) goto done;
    layout = LLVMCreateTargetDataLayout(machine);
    LLVMSetTarget(module, triple);
    LLVMSetModuleDataLayout(module, layout);
    status = LLVMTargetMachineEmitToFile(machine, module, (char *)destination, LLVMObjectFile, &error) != 0;

done:
    if (status) fprintf(stderr, "%s\n", error ? error : "LLVM native compilation failed");
    if (layout) LLVMDisposeTargetData(layout);
    if (machine) LLVMDisposeTargetMachine(machine);
    if (module) LLVMDisposeModule(module);
    LLVMDisposeMessage(error);
    LLVMDisposeMessage(cpu);
    LLVMDisposeMessage(features);
    LLVMDisposeMessage(triple);
    LLVMContextDispose(context);
    return status;
}
