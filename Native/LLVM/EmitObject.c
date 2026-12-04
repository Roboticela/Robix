#include "NativeLLVM.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--Verify"))
        return rx_llvm_object(argv[2], NULL, RobixLLVMDefault, 0);
    if (argc != 3 && argc != 5) {
        fprintf(stderr, "Usage: EmitObject module.ll output.o [None|Default|Aggressive Generic|Native]\n");
        return 1;
    }
    int level = RobixLLVMDefault;
    int native = 0;
    if (argc == 5) {
        if (!strcmp(argv[3], "None")) level = RobixLLVMUnoptimized;
        else if (!strcmp(argv[3], "Aggressive")) level = RobixLLVMAggressive;
        else if (strcmp(argv[3], "Default")) return 1;
        native = !strcmp(argv[4], "Native");
        if (!native && strcmp(argv[4], "Generic")) return 1;
    }
    return rx_llvm_object(argv[1], argv[2], level, native);
}
