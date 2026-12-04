#include <llvm-c/Core.h>
#include <llvm-c/Analysis.h>
#include <llvm-c/IRReader.h>
#include <llvm-c/TargetMachine.h>
#include <stdio.h>
#include <string.h>

// Short-lived native code generator. LLVM owns the parsed IR buffer.
int main(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        fprintf(stderr, "Usage: EmitObject module.ll output.o [None|Default|Aggressive Generic|Native]\n");
        return 1;
    }
    LLVMCodeGenOptLevel level = LLVMCodeGenLevelDefault;
    int native = 0;
    if (argc == 5) {
        if (!strcmp(argv[3], "None")) level = LLVMCodeGenLevelNone;
        else if (!strcmp(argv[3], "Aggressive")) level = LLVMCodeGenLevelAggressive;
        else if (strcmp(argv[3], "Default")) return 1;
        native = !strcmp(argv[4], "Native");
        if (!native && strcmp(argv[4], "Generic")) return 1;
    }
    if (LLVMInitializeNativeTarget() || LLVMInitializeNativeAsmPrinter() || LLVMInitializeNativeAsmParser()) return 1;
    LLVMContextRef context = LLVMContextCreate();
    LLVMMemoryBufferRef input;
    LLVMModuleRef module;
    char *error = NULL;
    if (LLVMCreateMemoryBufferWithContentsOfFile(argv[1], &input, &error) ||
        LLVMParseIRInContext(context, input, &module, &error)) goto failed;
    if (LLVMVerifyModule(module, LLVMReturnStatusAction, &error)) goto failed;
    LLVMDisposeMessage(error);
    error = NULL;
    char *triple = LLVMGetDefaultTargetTriple();
    LLVMTargetRef target;
    if (LLVMGetTargetFromTriple(triple, &target, &error)) goto failed;
    char *cpu = native ? LLVMGetHostCPUName() : NULL;
    char *features = native ? LLVMGetHostCPUFeatures() : NULL;
    LLVMTargetMachineRef machine = LLVMCreateTargetMachine(target, triple, cpu ? cpu : "generic",
        features ? features : "", level, LLVMRelocPIC, LLVMCodeModelDefault);
    if (cpu) LLVMDisposeMessage(cpu);
    if (features) LLVMDisposeMessage(features);
    if (!machine) return 1;
    LLVMSetTarget(module, triple);
    LLVMTargetDataRef layout = LLVMCreateTargetDataLayout(machine);
    LLVMSetModuleDataLayout(module, layout);
    if (LLVMTargetMachineEmitToFile(machine, module, argv[2], LLVMObjectFile, &error)) goto failed;
    LLVMDisposeTargetData(layout);
    LLVMDisposeTargetMachine(machine);
    LLVMDisposeMessage(triple);
    LLVMDisposeModule(module);
    LLVMContextDispose(context);
    return 0;
failed:
    fprintf(stderr, "%s\n", error ? error : "LLVM native compilation failed");
    LLVMDisposeMessage(error);
    return 1;
}
