#include "NativeLLVM.h"
#include <stdio.h>
#include <string.h>

static int usage(void) {
    fprintf(stderr, "Usage: EmitObject input.ll output.o [None|Default|Aggressive Generic|Native]\n"
                    "       EmitObject --Prepare input.ll output.ll | --Interpreter input.ll output.ll\n"
                    "       EmitObject --Verify input.ll | --Layout input.ll | --AbiInfo module | --TargetInfo\n"
                    "       EmitObject --CheckArtifact input --Kind Object|Executable|Shared|Static|Import|Link --Target name\n"
                    "Options: --Target name-or-triple --Cpu name --Features list --Relocation PIC|Static --CodeModel Default|Small\n");
    return 1;
}

int main(int argc, char **argv) {
    RobixLLVMOptions options = {NULL, RobixLLVMDefault, 0, RobixLLVMPIC, RobixLLVMDefaultCode, NULL, NULL, 0};
    const char *input = NULL, *output = NULL;
    int operation = RobixLLVMEmit, info = 0, index = 1;
    if (argc < 2) return usage();
    if (!strcmp(argv[1], "--CheckArtifact")) {
        if (argc != 7 || strcmp(argv[3], "--Kind") || strcmp(argv[5], "--Target")) return usage();
        return rx_llvm_artifact(argv[2], argv[6], argv[4]);
    }
    if (!strcmp(argv[index], "--TargetInfo")) {
        info = 1;
        ++index;
    } else {
        if (!strcmp(argv[index], "--Verify")) {
            operation = RobixLLVMVerify;
            ++index;
        } else if (!strcmp(argv[index], "--Layout")) {
            operation = RobixLLVMLayout;
            ++index;
        } else if (!strcmp(argv[index], "--Prepare")) {
            operation = RobixLLVMPrepare;
            ++index;
        } else if (!strcmp(argv[index], "--Interpreter")) {
            operation = RobixLLVMInterpreter;
            ++index;
        } else if (!strcmp(argv[index], "--AbiInfo")) {
            operation = RobixLLVMAbiInfo;
            ++index;
        } else if (!strcmp(argv[index], "--Assembly")) {
            operation = RobixLLVMAssembly;
            ++index;
        }
        if (index == argc) return usage();
        input = argv[index++];
        if (operation != RobixLLVMVerify && operation != RobixLLVMLayout && operation != RobixLLVMAbiInfo) {
            if (index == argc) return usage();
            output = argv[index++];
        }
    }
    if (index < argc && argv[index][0] != '-') {
        if (!strcmp(argv[index], "None")) options.optimization = RobixLLVMUnoptimized;
        else if (!strcmp(argv[index], "Aggressive")) options.optimization = RobixLLVMAggressive;
        else if (strcmp(argv[index], "Default")) return usage();
        if (++index == argc) return usage();
        options.host_cpu = !strcmp(argv[index], "Native");
        if (!options.host_cpu && strcmp(argv[index], "Generic")) return usage();
        ++index;
    }
    while (index < argc) {
        if (index + 1 == argc) return usage();
        const char *flag = argv[index++], *value = argv[index++];
        if (!strcmp(flag, "--Target")) options.triple = value;
        else if (!strcmp(flag, "--Cpu")) {
            options.host_cpu = !strcmp(value, "Native");
            options.cpu = options.host_cpu ? NULL : value;
        }
        else if (!strcmp(flag, "--Features")) options.processor_features = value;
        else if (!strcmp(flag, "--FunctionSections")) {
            if (strcmp(value, "On")) return usage();
            options.function_sections = 1;
        }
        else if (!strcmp(flag, "--Relocation")) {
            if (!strcmp(value, "Static")) options.relocation = RobixLLVMStatic;
            else if (!strcmp(value, "PIC")) options.relocation = RobixLLVMPIC;
            else return usage();
        } else if (!strcmp(flag, "--CodeModel")) {
            if (!strcmp(value, "Small")) options.code_model = RobixLLVMSmallCode;
            else if (!strcmp(value, "Default")) options.code_model = RobixLLVMDefaultCode;
            else return usage();
        } else return usage();
    }
    return info ? rx_llvm_target_info(&options) : rx_llvm_module(input, output, &options, operation);
}
