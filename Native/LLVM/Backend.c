#include "NativeLLVM.h"
#include "../Platform/Architecture/TargetTriple.h"
#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/IRReader.h>
#include <llvm-c/TargetMachine.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>

typedef struct {
    const char *name;
    const char *triple;
} TargetMapping;

static const TargetMapping targets[] = {
#include "LLVMTargets.inc"
};
static const struct { const char *arch, *name, *llvm; } cpus[] = {
#include "LLVMCPUs.inc"
};
static const struct { const char *arch, *name, *llvm; unsigned bit, dependencies; int required; } features[] = {
#include "LLVMFeatures.inc"
};
static const char *const optimizations[] = {"None", "Default", "Aggressive"};
static const char *const relocations[] = {"PIC", "Static"};
static const char *const code_models[] = {"Default", "Small"};

typedef struct {
    LLVMTargetMachineRef machine;
    LLVMTargetDataRef layout;
    const char *triple;
    char *layout_string;
    char *cpu;
    char *features;
    const char *selected_cpu;
    char overrides[256];
} ConfiguredTarget;

static const char *registered_triple(const char *value) {
    for (size_t index = 0; index < sizeof(targets) / sizeof(targets[0]); ++index)
        if (!strcmp(value, targets[index].name) || robix_target_triples_equal(value, targets[index].triple))
            return targets[index].triple;
    return NULL;
}

static void dispose_target(ConfiguredTarget *target) {
    if (target->layout) LLVMDisposeTargetData(target->layout);
    if (target->machine) LLVMDisposeTargetMachine(target->machine);
    LLVMDisposeMessage(target->layout_string);
    LLVMDisposeMessage(target->cpu);
    LLVMDisposeMessage(target->features);
}

static int select_processor(ConfiguredTarget *target, const RobixLLVMOptions *options) {
    size_t count = sizeof(features) / sizeof(features[0]);
    const char *arch = !strncmp(target->triple, "x86_64-", 7) ? "X64" : "ARM64";
    const char *cpu = options->cpu ? options->cpu : "Generic";
    const char *flag = options->processor_features;
    target->selected_cpu = NULL;
    for (size_t i = 0; i < sizeof(cpus) / sizeof(cpus[0]); ++i)
        if (!strcmp(arch, cpus[i].arch) && !strcmp(cpu, cpus[i].name))
            target->selected_cpu = cpus[i].llvm;
    if (!target->selected_cpu || (flag && *flag && (options->host_cpu || strcmp(cpu, "Generic")))) goto invalid;
    unsigned enabled = 0, disabled = 0, dependencies = 0;
    while (flag && *flag) {
        const char *comma = strchr(flag, ',');
        const size_t length = comma ? (size_t)(comma - flag) : strlen(flag);
        size_t i = 0;
        for (; i < count; ++i)
            if (length > 1 && !strcmp(arch, features[i].arch) && strlen(features[i].name) == length - 1 &&
                !strncmp(flag + 1, features[i].name, length - 1)) break;
        if (i == count || (*flag != '+' && *flag != '-') || ((enabled | disabled) & features[i].bit) ||
            (*flag == '-' && features[i].required) || (comma && !comma[1])) goto invalid;
        if (*flag == '+') {
            enabled |= features[i].bit;
            dependencies |= features[i].dependencies;
        } else disabled |= features[i].bit;
        flag = comma ? comma + 1 : NULL;
    }
    if (dependencies & disabled) goto invalid;
    enabled |= dependencies;
    size_t used = 0;
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(arch, features[i].arch) || !((enabled | disabled) & features[i].bit)) continue;
        const int written = snprintf(target->overrides + used, sizeof(target->overrides) - used,
                                     "%s%c%s", used ? "," : "", enabled & features[i].bit ? '+' : '-', features[i].llvm);
        if (written < 0 || (size_t)written >= sizeof(target->overrides) - used) goto invalid;
        used += (size_t)written;
    }
    return 0;

invalid:
    fprintf(stderr, "Target004: unsupported CPU or processor feature selection for '%s'\n", target->triple);
    return 1;
}

static int configure_target(ConfiguredTarget *configured, const RobixLLVMOptions *options) {
    const LLVMCodeGenOptLevel optimization[] = {
        LLVMCodeGenLevelNone, LLVMCodeGenLevelDefault, LLVMCodeGenLevelAggressive
    };
    const LLVMRelocMode relocation[] = {LLVMRelocPIC, LLVMRelocStatic};
    const LLVMCodeModel code_model[] = {LLVMCodeModelDefault, LLVMCodeModelSmall};
    if (!options || options->optimization < RobixLLVMUnoptimized || options->optimization > RobixLLVMAggressive ||
        options->relocation < RobixLLVMPIC || options->relocation > RobixLLVMStatic ||
        options->code_model < RobixLLVMDefaultCode || options->code_model > RobixLLVMSmallCode) return 1;
    char *host = LLVMGetDefaultTargetTriple();
    const char *requested = options->triple ? options->triple : host;
    configured->triple = registered_triple(requested);
    if (!configured->triple || (!options->triple && !robix_matches_process_triple(host))) {
        fprintf(stderr, "Target003: unavailable LLVM target '%s'\n", requested);
        LLVMDisposeMessage(host);
        return 1;
    }
    if (options->host_cpu && (!robix_matches_process_triple(configured->triple) ||
                              !robix_target_triples_equal(host, configured->triple))) {
        fprintf(stderr, "Target003: Native CPU requires the LLVM host target\n");
        LLVMDisposeMessage(host);
        return 1;
    }
    LLVMDisposeMessage(host);
    if (select_processor(configured, options)) return 1;

    LLVMInitializeAllTargetInfos();
    LLVMInitializeAllTargets();
    LLVMInitializeAllTargetMCs();
    LLVMInitializeAllAsmPrinters();
    LLVMInitializeAllAsmParsers();
    LLVMTargetRef target = NULL;
    char *error = NULL;
    if (LLVMGetTargetFromTriple(configured->triple, &target, &error)) {
        fprintf(stderr, "Target003: unavailable LLVM backend for '%s': %s\n",
                configured->triple, error ? error : "LLVM target lookup failed");
        LLVMDisposeMessage(error);
        return 1;
    }
    if (options->host_cpu) {
        configured->cpu = LLVMGetHostCPUName();
        configured->features = LLVMGetHostCPUFeatures();
    }
    configured->machine = LLVMCreateTargetMachine(target, configured->triple,
        configured->cpu ? configured->cpu : configured->selected_cpu,
        configured->features ? configured->features : configured->overrides,
        optimization[options->optimization], relocation[options->relocation], code_model[options->code_model]);
    if (!configured->machine) {
        fprintf(stderr, "Target003: unable to create target machine for '%s'\n", configured->triple);
        return 1;
    }
    configured->layout = LLVMCreateTargetDataLayout(configured->machine);
    configured->layout_string = LLVMCopyStringRepOfTargetData(configured->layout);
    return 0;
}

int rx_llvm_target_info(const RobixLLVMOptions *options) {
    ConfiguredTarget target = {0};
    int status = configure_target(&target, options);
    if (!status)
        printf("{\"TargetTriple\":\"%s\",\"DataLayout\":\"%s\",\"Cpu\":\"%s\",\"Features\":\"%s\","
               "\"Relocation\":\"%s\",\"CodeModel\":\"%s\",\"Optimization\":\"%s\"}\n",
               target.triple, target.layout_string, target.cpu ? target.cpu : target.selected_cpu,
               target.features ? target.features : target.overrides, relocations[options->relocation],
               code_models[options->code_model], optimizations[options->optimization]);
    dispose_target(&target);
    return status;
}

static int prepare_module(LLVMModuleRef module, const ConfiguredTarget *target) {
    const char *input_triple = LLVMGetTarget(module);
    if (*input_triple && !robix_target_triples_equal(input_triple, target->triple)) {
        fprintf(stderr, "Target002: module target '%s' is incompatible with the selected target '%s'\n",
                input_triple, target->triple);
        return 1;
    }
    const char *input_layout = LLVMGetDataLayoutStr(module);
    if (*input_layout && strcmp(input_layout, target->layout_string)) {
        fprintf(stderr, "Target002: module data layout is incompatible with the selected target ABI\n");
        return 1;
    }
    LLVMSetTarget(module, target->triple);
    LLVMSetModuleDataLayout(module, target->layout);
    return 0;
}

static int write_module(LLVMModuleRef module, const char *destination, LLVMMemoryBufferRef original, char **error) {
    if (LLVMPrintModuleToFile(module, destination, error)) return 1;
    /* LLVM's IR printer drops comments. Retain the seed's toolchain directives. */
    const char *line = LLVMGetBufferStart(original);
    const char *end = line + LLVMGetBufferSize(original);
    FILE *file = NULL;
    int failed = 0;
    const char prefix[] = "; robix.";
    while (line < end) {
        const char *newline = memchr(line, '\n', (size_t)(end - line));
        const char *next = newline ? newline + 1 : end;
        if ((size_t)(next - line) >= sizeof(prefix) - 1 && !memcmp(line, prefix, sizeof(prefix) - 1)) {
            if (!file) {
#ifdef _WIN32
                fopen_s(&file, destination, "ab");
#else
                file = fopen(destination, "ab");
#endif
            }
            if (!file || fwrite(line, 1, (size_t)(next - line), file) != (size_t)(next - line) ||
                (!newline && fputc('\n', file) == EOF)) {
                failed = 1;
                break;
            }
        }
        line = next;
    }
    if (file && fclose(file)) failed = 1;
    if (failed) fprintf(stderr, "could not write Robix directives to '%s'\n", destination);
    return failed;
}

static int fixed_layout_type(LLVMTypeRef type, unsigned depth) {
    if (!depth || !LLVMTypeIsSized(type)) return 0;
    switch (LLVMGetTypeKind(type)) {
    case LLVMScalableVectorTypeKind: return 0;
    case LLVMArrayTypeKind: return fixed_layout_type(LLVMGetElementType(type), depth - 1);
    case LLVMStructTypeKind:
        for (unsigned i = 0; i < LLVMCountStructElementTypes(type); ++i)
            if (!fixed_layout_type(LLVMStructGetTypeAtIndex(type, i), depth - 1)) return 0;
        break;
    default: break;
    }
    return 1;
}

static int layout_report(LLVMModuleRef module, const ConfiguredTarget *target) {
    for (LLVMValueRef value = LLVMGetFirstGlobal(module); value; value = LLVMGetNextGlobal(value)) {
        if (!fixed_layout_type(LLVMGlobalGetValueType(value), 32)) {
            fprintf(stderr, "Layout001: layout query requires a fixed-size type\n");
            return 1;
        }
    }
    printf("{\"TargetTriple\":\"%s\",\"Endianness\":\"%s\",\"Types\":[", target->triple,
           LLVMByteOrder(target->layout) == LLVMLittleEndian ? "Little" : "Big");
    const char *separator = "";
    for (LLVMValueRef value = LLVMGetFirstGlobal(module); value; value = LLVMGetNextGlobal(value)) {
        LLVMTypeRef type = LLVMGlobalGetValueType(value);
        printf("%s{\"Size\":%" PRIu64 ",\"Alignment\":%u", separator,
               (uint64_t)LLVMABISizeOfType(target->layout, type), LLVMABIAlignmentOfType(target->layout, type));
        separator = ",";
        if (LLVMGetTypeKind(type) == LLVMArrayTypeKind)
            printf(",\"Stride\":%" PRIu64, (uint64_t)LLVMABISizeOfType(target->layout, LLVMGetElementType(type)));
        if (LLVMGetTypeKind(type) == LLVMStructTypeKind) {
            printf(",\"Offsets\":[");
            for (unsigned i = 0; i < LLVMCountStructElementTypes(type); ++i)
                printf("%s%" PRIu64, i ? "," : "", (uint64_t)LLVMOffsetOfElement(target->layout, type, i));
            printf("]");
        }
        printf("}");
    }
    printf("]}\n");
    return 0;
}

int rx_llvm_module(const char *input_path, const char *destination, const RobixLLVMOptions *options, int operation) {
    if (!input_path || operation < RobixLLVMVerify || operation > RobixLLVMLayout ||
        (operation != RobixLLVMVerify && operation != RobixLLVMLayout && !destination)) return 1;
    if (destination && !strcmp(input_path, destination)) {
        fprintf(stderr, "LLVM input and output must use separate paths\n");
        return 1;
    }
    ConfiguredTarget target = {0};
    if (configure_target(&target, options)) {
        dispose_target(&target);
        return 1;
    }
    LLVMContextRef context = LLVMContextCreate();
    LLVMMemoryBufferRef input, original = NULL;
    LLVMModuleRef module = NULL;
    char *error = NULL;
    int status = 1;
    if (LLVMCreateMemoryBufferWithContentsOfFile(input_path, &input, &error)) goto done;
    if (operation == RobixLLVMPrepare) {
        original = input;
        input = LLVMCreateMemoryBufferWithMemoryRangeCopy(
            LLVMGetBufferStart(original), LLVMGetBufferSize(original), input_path);
    }
    /* The parser consumes its input buffer on success and on failure. */
    if (LLVMParseIRInContext(context, input, &module, &error)) goto done;
    if (prepare_module(module, &target)) goto done;
    if (options->cpu || options->host_cpu || *target.overrides) {
        const char *cpu = target.cpu ? target.cpu : target.selected_cpu;
        const char *features_string = target.features ? target.features : target.overrides;
        LLVMAttributeRef cpu_attribute = LLVMCreateStringAttribute(context, "target-cpu", 10, cpu, (unsigned)strlen(cpu));
        LLVMAttributeRef feature_attribute = LLVMCreateStringAttribute(context, "target-features", 15,
                                                    features_string, (unsigned)strlen(features_string));
        for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function)) {
            if (LLVMIsDeclaration(function)) continue;
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, cpu_attribute);
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, feature_attribute);
        }
    }
    if (LLVMVerifyModule(module, LLVMReturnStatusAction, &error)) goto done;
    LLVMDisposeMessage(error);
    error = NULL;
    if (operation == RobixLLVMEmit || operation == RobixLLVMAssembly)
        status = LLVMTargetMachineEmitToFile(target.machine, module, (char *)destination,
                                            operation == RobixLLVMEmit ? LLVMObjectFile : LLVMAssemblyFile, &error);
    else if (operation == RobixLLVMPrepare) {
        size_t source_length = 0;
        const char *source = LLVMGetSourceFileName(module, &source_length);
        if (source_length == strlen(input_path) && !strncmp(source, input_path, source_length))
            LLVMSetSourceFileName(module, "Robix", 5);
        LLVMSetModuleIdentifier(module, "Robix", 5);
        status = write_module(module, destination, original, &error);
    }
    else if (operation == RobixLLVMLayout) status = layout_report(module, &target);
    else status = 0;

done:
    if (error) fprintf(stderr, "%s\n", error);
    if (original) LLVMDisposeMemoryBuffer(original);
    if (module) LLVMDisposeModule(module);
    LLVMDisposeMessage(error);
    LLVMContextDispose(context);
    dispose_target(&target);
    return status;
}

int rx_llvm_object(const char *input_path, const char *destination, int optimization, int host_cpu) {
    const RobixLLVMOptions options = {NULL, optimization, host_cpu, RobixLLVMPIC, RobixLLVMDefaultCode, NULL, NULL};
    return rx_llvm_module(input_path, destination, &options, destination ? RobixLLVMEmit : RobixLLVMVerify);
}
