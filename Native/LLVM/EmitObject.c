#include "NativeLLVM.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#endif

static int usage(void) {
    fprintf(stderr, "Usage: EmitObject input.ll output.o [None|Default|Aggressive Generic|Native]\n"
                    "       EmitObject --Prepare input.ll output.ll | --Interpreter input.ll output.ll\n"
                    "       EmitObject --Verify input.ll | --Layout input.ll | --AbiInfo module | --TargetInfo\n"
                    "       EmitObject --CheckArtifact input --Kind Object|Executable|ExecutablePIE|ExecutableFixed|Freestanding|Shared|Static|Import|Link --Target name\n"
                    "Options: --Target name-or-triple --Cpu name --Features list --Relocation PIC|Static --CodeModel Default|Small|Large\n");
    return 1;
}

static int run(int argc, char **argv) {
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
            else if (!strcmp(value, "Large")) options.code_model = RobixLLVMLargeCode;
            else if (!strcmp(value, "Default")) options.code_model = RobixLLVMDefaultCode;
            else return usage();
        } else return usage();
    }
    return info ? rx_llvm_target_info(&options) : rx_llvm_module(input, output, &options, operation);
}

#ifdef _WIN32
int wmain(int argc, wchar_t **wide) {
    char **utf8 = calloc((size_t)argc + 1, sizeof(*utf8));
    if (!utf8) return 1;
    int count = 0;
    for (; count < argc; ++count) {
        const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[count], -1,
                                             NULL, 0, NULL, NULL);
        if (!bytes) break;
        utf8[count] = malloc((size_t)bytes);
        if (!utf8[count]) break;
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[count], -1,
                                 utf8[count], bytes, NULL, NULL)) break;
    }
    const int status = count == argc ? run(argc, utf8) : 1;
    if (count != argc) fputs("cannot encode LLVM tool arguments as UTF-8\n", stderr);
    for (int index = 0; index < argc; ++index) free(utf8[index]);
    free(utf8);
    return status;
}
#else
int main(int argc, char **argv) { return run(argc, argv); }
#endif
