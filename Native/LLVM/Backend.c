#include "NativeLLVM.h"
#include "RobixInternalAbi.h"
#include "../Platform/Architecture/TargetTriple.h"
#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/IRReader.h>
#include <llvm-c/Object.h>
#include <llvm-c/TargetMachine.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <stdlib.h>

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
static const char *const code_models[] = {"Default", "Small", "Large"};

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

typedef enum { ArtifactInvalid, ArtifactObject, ArtifactExecutable, ArtifactShared, ArtifactImport,
               ArtifactBitcode } ArtifactType;

static unsigned artifact_u16(const unsigned char *bytes) {
    return (unsigned)bytes[0] | (unsigned)bytes[1] << 8;
}

static uint32_t artifact_u32(const unsigned char *bytes) {
    return artifact_u16(bytes) | (uint32_t)artifact_u16(bytes + 2) << 16;
}

static uint64_t artifact_u64(const unsigned char *bytes) {
    return artifact_u32(bytes) | (uint64_t)artifact_u32(bytes + 4) << 32;
}

static int freestanding_elf_sections(const unsigned char *bytes, size_t size,
                                    uint64_t program, unsigned program_stride, unsigned programs) {
    const uint64_t table = artifact_u64(bytes + 40);
    const unsigned stride = artifact_u16(bytes + 58), count = artifact_u16(bytes + 60), names = artifact_u16(bytes + 62);
    if (!count) return 1;
    if (table > size || stride < 64 || count > (size - table) / stride || names >= count) return 0;
    const unsigned char *strings = bytes + table + (size_t)names * stride;
    const uint64_t start = artifact_u64(strings + 24), extent = artifact_u64(strings + 32);
    if (start > size || extent > size - start) return 0;
    for (unsigned index = 0; index < count; ++index) {
        const unsigned char *section = bytes + table + (size_t)index * stride;
        const uint64_t flags = artifact_u64(section + 8), length = artifact_u64(section + 32);
        if (!(flags & 2) || !length) continue;
        if ((flags & 5) == 5) return 0;
        const uint32_t kind = artifact_u32(section + 4);
        if (flags & 0x400 || (kind >= 14 && kind <= 16)) return 0;
        const uint32_t name = artifact_u32(section);
        if (name >= extent) return 0;
        const unsigned char *spelling = bytes + start + name;
        const uint64_t remaining = extent - name;
        const int vectors = remaining >= sizeof(".vectors") && !memcmp(spelling, ".vectors", sizeof(".vectors"));
        const int readonly = remaining >= sizeof(".rodata") &&
            !memcmp(spelling, ".rodata", 7) && (spelling[7] == 0 || spelling[7] == '.');
        if (remaining >= 6 && !memcmp(spelling, ".debug", 6)) return 0;
        if (remaining >= 6 && !memcmp(spelling, ".text", 5) &&
            (spelling[5] == 0 || spelling[5] == '.') && !(flags & 4)) return 0;
        const uint64_t address = artifact_u64(section + 16), alignment = artifact_u64(section + 48);
        if (((vectors || readonly) && (flags & 1)) || (vectors && ((alignment && address % alignment) ||
            (artifact_u16(bytes + 18) == 183 && (address % 2048 || alignment < 2048))))) return 0;
        int mapped = 0;
        for (unsigned region = 0; region < programs; ++region) {
            const unsigned char *segment = bytes + program + (size_t)region * program_stride;
            if (artifact_u32(segment) != 1) continue;
            const uint32_t mode = artifact_u32(segment + 4);
            const uint64_t base = artifact_u64(segment + 16), extent = artifact_u64(segment + 40);
            if (address < base || address - base > extent || length > extent - (address - base)) continue;
            if ((vectors || readonly) && (mode & 2)) return 0;
            if (((flags & 1) && !(mode & 2)) || ((flags & 4) && !(mode & 1))) continue;
            if (kind != 8) {
                const uint64_t offset = artifact_u64(section + 24), file = artifact_u64(segment + 8);
                const uint64_t stored = artifact_u64(segment + 32);
                if (offset < file || offset - file != address - base ||
                    offset - file > stored || length > stored - (offset - file)) continue;
            }
            mapped = 1;
        }
        if (!mapped) return 0;
    }
    return 1;
}

static int image_permissions(const unsigned char *bytes, size_t size, int windows) {
    if (windows) {
        const size_t pe = artifact_u32(bytes + 60);
        const unsigned optional_size = artifact_u16(bytes + pe + 20);
        const size_t table = pe + 24 + optional_size;
        const unsigned sections = artifact_u16(bytes + pe + 6);
        if (optional_size < 112 || table > size || sections > (size - table) / 40) return 0;
        for (unsigned index = 0; index < sections; ++index) {
            const unsigned char *section = bytes + table + index * 40;
            const uint32_t flags = artifact_u32(section + 36);
            if ((flags & 0xa0000000) == 0xa0000000) return 0;
        }
        return 1;
    }
    const uint64_t table = artifact_u64(bytes + 32);
    const unsigned stride = artifact_u16(bytes + 54), count = artifact_u16(bytes + 56);
    if (table > size || stride < 56 || count > (size - table) / stride) return 0;
    for (unsigned index = 0; index < count; ++index) {
        const unsigned char *segment = bytes + table + (size_t)index * stride;
        if (artifact_u32(segment) == 1 && (artifact_u32(segment + 4) & 3) == 3) return 0;
    }
    return 1;
}

static int executable_position(const unsigned char *data, int windows, int pie) {
    if (windows) {
        const size_t optional = artifact_u32(data + 60) + 24;
        return !!(artifact_u16(data + optional + 70) & 0x40) == pie;
    }
    if (!pie) return artifact_u16(data + 16) == 2;
    if (artifact_u16(data + 16) != 3) return 0;
    const uint64_t table = artifact_u64(data + 32);
    const unsigned stride = artifact_u16(data + 54), count = artifact_u16(data + 56);
    for (unsigned index = 0; index < count; ++index)
        if (artifact_u32(data + table + (size_t)index * stride) == 3) return 1;
    return 0;
}

static int freestanding_artifact(const unsigned char *bytes, size_t size, int windows) {
    if (windows) {
        const size_t pe = artifact_u32(bytes + 60);
        const size_t optional = pe + 24;
        const unsigned extent = artifact_u16(bytes + pe + 20);
        if (extent < 112 || extent > size - optional) return 0;
        const unsigned directories = artifact_u32(bytes + optional + 108);
        const unsigned loader_directories[] = {1, 9, 13};
        for (unsigned i = 0; i < sizeof(loader_directories) / sizeof(loader_directories[0]); ++i) {
            const unsigned index = loader_directories[i];
            if (index < directories && (extent < 120 + 8 * index ||
                artifact_u32(bytes + optional + 112 + 8 * index))) return 0;
        }
        return 1;
    }
    const uint64_t table = artifact_u64(bytes + 32), entry = artifact_u64(bytes + 24);
    const unsigned stride = artifact_u16(bytes + 54), count = artifact_u16(bytes + 56);
    if (artifact_u16(bytes + 16) != 2 || table > size || stride < 56 || count > (size - table) / stride)
        return 0;
    int executable_entry = 0;
    for (unsigned index = 0; index < count; ++index) {
        const unsigned char *segment = bytes + table + (size_t)index * stride;
        const uint32_t kind = artifact_u32(segment), flags = artifact_u32(segment + 4);
        if (kind == 2 || kind == 3 || kind == 7) return 0;
        if (kind != 1) continue;
        const uint64_t offset = artifact_u64(segment + 8), address = artifact_u64(segment + 16);
        const uint64_t stored = artifact_u64(segment + 32), loaded = artifact_u64(segment + 40);
        if ((flags & 3) == 3 || offset > size || stored > size - offset || stored > loaded) return 0;
        if ((flags & 1) && entry >= address && entry - address < stored) executable_entry = 1;
    }
    return executable_entry && freestanding_elf_sections(bytes, size, table, stride, count);
}

static ArtifactType artifact_kind(const unsigned char *bytes, size_t size, const char *target, int windows,
                                  unsigned machine, int allow_bitcode) {
    if (size < 4) return ArtifactInvalid;
    const char *data = (const char *)bytes;
    LLVMMemoryBufferRef buffer = LLVMCreateMemoryBufferWithMemoryRange(data, size, "native artifact", 0);
    LLVMContextRef context = LLVMContextCreate();
    ArtifactType kind = ArtifactInvalid;
    char *error = NULL;
    if (allow_bitcode && (!memcmp(bytes, "BC\xc0\xde", 4) || !memcmp(bytes, "\xde\xc0\x17\x0b", 4))) {
        LLVMModuleRef module;
        if (!LLVMParseIRInContext(context, buffer, &module, &error)) {
            if (robix_target_triples_equal(LLVMGetTarget(module), target)) kind = ArtifactBitcode;
            LLVMDisposeModule(module);
        }
    } else {
        LLVMBinaryRef binary = LLVMCreateBinary(buffer, context, &error);
        if (binary) {
            const LLVMBinaryType type = LLVMBinaryGetType(binary);
            if (windows && (type == LLVMBinaryTypeCOFF || type == LLVMBinaryTypeCOFFImportFile) && size >= 20) {
                if (size >= 64 && !memcmp(bytes, "MZ", 2)) {
                    const size_t pe = artifact_u32(bytes + 60);
                    if (pe <= size && size - pe >= 44 && !memcmp(bytes + pe, "PE\0\0", 4) &&
                        artifact_u16(bytes + pe + 4) == machine && artifact_u16(bytes + pe + 24) == 0x20b &&
                        (artifact_u16(bytes + pe + 22) & 2)) {
                        if (artifact_u16(bytes + pe + 22) & 0x2000) kind = ArtifactShared;
                        else if (artifact_u32(bytes + pe + 40)) kind = ArtifactExecutable;
                    }
                } else {
                    const unsigned id = artifact_u32(bytes) == 0xffff0000 ? artifact_u16(bytes + 6) : artifact_u16(bytes);
                    if (id == machine) kind = type == LLVMBinaryTypeCOFFImportFile ? ArtifactImport : ArtifactObject;
                }
            } else if (!windows && type == LLVMBinaryTypeELF64L && size >= 64 &&
                       artifact_u16(bytes + 18) == machine) {
                const unsigned elf_kind = artifact_u16(bytes + 16);
                if (elf_kind == 1) kind = ArtifactObject;
                if (elf_kind == 2 && artifact_u64(bytes + 24)) kind = ArtifactExecutable;
                if (elf_kind == 3) kind = artifact_u64(bytes + 24) ? ArtifactExecutable : ArtifactShared;
            }
            LLVMDisposeBinary(binary);
        }
        LLVMDisposeMemoryBuffer(buffer);
    }
    LLVMDisposeMessage(error);
    LLVMContextDispose(context);
    return kind;
}

static int archive_decimal(const unsigned char *bytes, size_t width, size_t *result) {
    while (width && bytes[width - 1] == ' ') --width;
    if (!width) return 0;
    *result = 0;
    for (size_t i = 0; i < width; ++i) {
        if (bytes[i] < '0' || bytes[i] > '9' || *result > (SIZE_MAX - 9) / 10) return 0;
        *result = *result * 10 + (size_t)(bytes[i] - '0');
    }
    return 1;
}

static int artifact_archive(const unsigned char *archive, size_t size, const char *triple, int windows,
                            unsigned machine, const char *role) {
    size_t offset = 8;
    int objects = 0, imports = 0;
    while (offset < size) {
        if (size - offset < 60 || memcmp(archive + offset + 58, "`\n", 2)) return 0;
        const unsigned char *name = archive + offset;
        size_t width = 16, length;
        if (!archive_decimal(name + 48, 10, &length) || length > size - offset - 60) return 0;
        const unsigned char *data = archive + offset + 60;
        offset += 60 + length;
        if (length % 2) {
            if (offset == size || archive[offset++] != '\n') return 0;
        }
        while (width && name[width - 1] == ' ') --width;
        if (width >= 3 && !memcmp(name, "#1/", 3)) {
            if (!archive_decimal(name + 3, width - 3, &width) || width > length) return 0;
            name = data;
            data += width;
            length -= width;
        }
        if ((width == 1 && !memcmp(name, "/", 1)) || (width == 2 && !memcmp(name, "//", 2)) ||
            (width == 7 && !memcmp(name, "/SYM64/", 7)) || (width >= 9 && !memcmp(name, "__.SYMDEF", 9)))
            continue;
        const ArtifactType kind = artifact_kind(data, length, triple, windows, machine, 1);
        if (kind == ArtifactImport) imports = 1;
        else if (kind == ArtifactObject || kind == ArtifactBitcode) objects = 1;
        else return 0;
    }
    if (!strcmp(role, "Import")) return imports;
    if (!strcmp(role, "Static")) return objects && !imports;
    return objects || imports;
}

int ROBIX_NATIVE_CALL rx_llvm_artifact(const char *path, const char *target, const char *role) {
    const char *triple = registered_triple(target);
    if (!triple) {
        fprintf(stderr, "Target001: unknown native target '%s'\n", target);
        return 1;
    }
    const int windows = strstr(triple, "-windows-") != NULL;
    const int x64 = !strncmp(triple, "x86_64-", 7);
    const unsigned machine = windows ? (x64 ? 0x8664 : 0xaa64) : (x64 ? 62 : 183);
    LLVMMemoryBufferRef buffer;
    char *error = NULL;
    if (LLVMCreateMemoryBufferWithContentsOfFile(path, &buffer, &error)) {
        LLVMDisposeMessage(error);
        fprintf(stderr, "Artifact001: cannot read '%s'\n", path);
        return 1;
    }
    const unsigned char *data = (const unsigned char *)LLVMGetBufferStart(buffer);
    const size_t size = LLVMGetBufferSize(buffer);
    const int link = !strcmp(role, "Link");
    int valid = 0;
    if (size >= 8 && !memcmp(data, "!<arch>\n", 8)) {
        if (link || !strcmp(role, "Static") || !strcmp(role, "Import"))
            valid = artifact_archive(data, size, triple, windows, machine, role);
    } else {
        const ArtifactType kind = artifact_kind(data, size, triple, windows, machine, link);
        const int permissions = (kind != ArtifactExecutable && kind != ArtifactShared) || image_permissions(data, size, windows);
        valid = permissions && ((kind == ArtifactObject && (link || !strcmp(role, "Object"))) ||
                (kind == ArtifactExecutable && !strcmp(role, "Executable")) ||
                (kind == ArtifactExecutable && !strcmp(role, "ExecutablePIE") && executable_position(data, windows, 1)) ||
                (kind == ArtifactExecutable && !strcmp(role, "ExecutableFixed") && executable_position(data, windows, 0)) ||
                (kind == ArtifactExecutable && !strcmp(role, "Freestanding") && freestanding_artifact(data, size, windows)) ||
                (kind == ArtifactShared && (link || !strcmp(role, "Shared"))) ||
                (link && (kind == ArtifactBitcode || kind == ArtifactImport)));
    }
    LLVMDisposeMemoryBuffer(buffer);
    if (!valid) fprintf(stderr, "Artifact001: '%s' is not a compatible %s artifact for %s\n", path, role, target);
    return !valid;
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
    const LLVMCodeModel code_model[] = {LLVMCodeModelDefault, LLVMCodeModelSmall, LLVMCodeModelLarge};
    if (!options || options->optimization < RobixLLVMUnoptimized || options->optimization > RobixLLVMAggressive ||
        options->relocation < RobixLLVMPIC || options->relocation > RobixLLVMStatic ||
        options->code_model < RobixLLVMDefaultCode || options->code_model > RobixLLVMLargeCode) return 1;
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
    if (options->code_model == RobixLLVMLargeCode &&
        (options->relocation != RobixLLVMStatic || strstr(configured->triple, "-windows-"))) {
        fprintf(stderr, "Target004: Large code model requires static relocation on an ELF target\n");
        return 1;
    }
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
               "\"Relocation\":\"%s\",\"CodeModel\":\"%s\",\"Optimization\":\"%s\",\"NativeRuntimeAbi\":%u}\n",
               target.triple, target.layout_string, target.cpu ? target.cpu : target.selected_cpu,
               target.features ? target.features : target.overrides, relocations[options->relocation],
               code_models[options->code_model], optimizations[options->optimization], (unsigned)ROBIX_NATIVE_RUNTIME_ABI);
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

static void set_function_sections(LLVMModuleRef module) {
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function)) {
        if (LLVMIsDeclaration(function)) continue;
        const char *existing = LLVMGetSection(function);
        if (existing && *existing) continue;
        size_t length;
        const char *name = LLVMGetValueName2(function, &length);
        static const char legal[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$";
        char section[1024];
        if (!length || length > sizeof(section) - 7) continue;
        size_t index = 0;
        while (index < length && memchr(legal, name[index], sizeof(legal) - 1)) ++index;
        if (index != length) continue;
        memcpy(section, ".text.", 6);
        memcpy(section + 6, name, length);
        section[6 + length] = '\0';
        LLVMSetSection(function, section);
    }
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

static void layout_shape(LLVMTargetDataRef target, LLVMTypeRef type) {
    const LLVMTypeKind kind = LLVMGetTypeKind(type);
    printf("[%u,%" PRIu64 ",%u", (unsigned)kind, (uint64_t)LLVMABISizeOfType(target, type),
           LLVMABIAlignmentOfType(target, type));
    switch (kind) {
    case LLVMIntegerTypeKind: printf(",%u", LLVMGetIntTypeWidth(type)); break;
    case LLVMPointerTypeKind: printf(",%u", LLVMGetPointerAddressSpace(type)); break;
    case LLVMArrayTypeKind:
        printf(",%" PRIu64 ",", LLVMGetArrayLength2(type));
        layout_shape(target, LLVMGetElementType(type));
        break;
    case LLVMVectorTypeKind:
        printf(",%u,", LLVMGetVectorSize(type));
        layout_shape(target, LLVMGetElementType(type));
        break;
    case LLVMStructTypeKind:
        printf(",%d", LLVMIsPackedStruct(type));
        for (unsigned i = 0; i < LLVMCountStructElementTypes(type); ++i) {
            printf(",%" PRIu64 ",", (uint64_t)LLVMOffsetOfElement(target, type, i));
            layout_shape(target, LLVMStructGetTypeAtIndex(type, i));
        }
        break;
    default: break;
    }
    printf("]");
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
    printf("],\"Contracts\":{");
    separator = "";
    for (LLVMValueRef value = LLVMGetFirstGlobal(module); value; value = LLVMGetNextGlobal(value)) {
        size_t size;
        const unsigned char *name = (const unsigned char *)LLVMGetValueName2(value, &size);
        printf("%s\"", separator);
        for (size_t i = 0; i < size; ++i) {
            const unsigned char byte = name[i];
            if (byte < 32 || byte >= 127 || byte == '\\' || byte == '"')
                printf("\\u%04x", (unsigned)byte);
            else
                putchar(byte);
        }
        printf("\":");
        layout_shape(target->layout, LLVMGlobalGetValueType(value));
        separator = ",";
    }
    printf("}}\n");
    return 0;
}

static unsigned aggregate_elements(LLVMTypeRef type) {
    if (LLVMGetTypeKind(type) == LLVMStructTypeKind) return LLVMCountStructElementTypes(type);
    if (LLVMGetTypeKind(type) == LLVMArrayTypeKind) return LLVMGetArrayLength(type);
    return 0;
}

static LLVMTypeRef aggregate_element(LLVMTypeRef type, unsigned index) {
    return LLVMGetTypeKind(type) == LLVMStructTypeKind ? LLVMStructGetTypeAtIndex(type, index) : LLVMGetElementType(type);
}

static LLVMValueRef element_address(LLVMBuilderRef builder, LLVMTypeRef type, LLVMValueRef address, unsigned index,
                                   LLVMTypeRef index_type) {
    LLVMValueRef indices[] = {LLVMConstInt(index_type, 0, 0), LLVMConstInt(index_type, index, 0)};
    return LLVMBuildInBoundsGEP2(builder, type, address, indices, 2, "");
}

/* lli cannot evaluate aggregate constants or load an aggregate directly. */
static LLVMValueRef interpreter_load(LLVMBuilderRef builder, LLVMTypeRef type, LLVMValueRef address,
                                     LLVMTypeRef index_type) {
    const LLVMTypeKind kind = LLVMGetTypeKind(type);
    if (kind != LLVMStructTypeKind && kind != LLVMArrayTypeKind) {
        LLVMValueRef load = LLVMBuildLoad2(builder, type, address, "");
        LLVMSetAlignment(load, 1);
        return load;
    }
    LLVMValueRef value = LLVMGetUndef(type);
    for (unsigned i = 0; i < aggregate_elements(type); ++i) {
        LLVMValueRef field = element_address(builder, type, address, i, index_type);
        LLVMValueRef load = interpreter_load(builder, aggregate_element(type, i), field, index_type);
        value = LLVMBuildInsertValue(builder, value, load, i, "");
    }
    return value;
}

static void interpreter_store(LLVMBuilderRef builder, LLVMValueRef value, LLVMValueRef address,
                              LLVMTypeRef index_type) {
    LLVMTypeRef type = LLVMTypeOf(value);
    const LLVMTypeKind kind = LLVMGetTypeKind(type);
    if (kind != LLVMStructTypeKind && kind != LLVMArrayTypeKind) {
        LLVMSetAlignment(LLVMBuildStore(builder, value, address), 1);
        return;
    }
    for (unsigned i = 0; i < aggregate_elements(type); ++i) {
        LLVMValueRef field = element_address(builder, type, address, i, index_type);
        interpreter_store(builder, LLVMBuildExtractValue(builder, value, i, ""), field, index_type);
    }
}

static int interpreter_aggregates(LLVMModuleRef module, LLVMContextRef context) {
    LLVMBuilderRef builder = LLVMCreateBuilderInContext(context);
    LLVMTypeRef index_type = LLVMInt32TypeInContext(context);
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function))
        for (LLVMBasicBlockRef block = LLVMGetFirstBasicBlock(function); block; block = LLVMGetNextBasicBlock(block))
            for (LLVMValueRef instruction = LLVMGetFirstInstruction(block), next; instruction; instruction = next) {
                next = LLVMGetNextInstruction(instruction);
                const LLVMOpcode opcode = LLVMGetInstructionOpcode(instruction);
                for (int i = 0; i < LLVMGetNumOperands(instruction); ++i) {
                    LLVMValueRef operand = LLVMGetOperand(instruction, (unsigned)i);
                    LLVMTypeRef type = LLVMTypeOf(operand);
                    const LLVMTypeKind kind = LLVMGetTypeKind(type);
                    if ((kind != LLVMStructTypeKind && kind != LLVMArrayTypeKind) ||
                        !LLVMIsConstant(operand) || LLVMIsUndef(operand) || LLVMIsPoison(operand)) continue;
                    LLVMValueRef data = LLVMAddGlobal(module, type, ".robix.interpreter.aggregate");
                    LLVMSetInitializer(data, operand);
                    LLVMSetGlobalConstant(data, 1);
                    LLVMSetLinkage(data, LLVMPrivateLinkage);
                    LLVMValueRef position = instruction;
                    if (opcode == LLVMPHI)
                        position = LLVMGetBasicBlockTerminator(LLVMGetIncomingBlock(instruction, (unsigned)i));
                    LLVMPositionBuilderBefore(builder, position);
                    LLVMSetOperand(instruction, (unsigned)i, interpreter_load(builder, type, data, index_type));
                }
                if (opcode != LLVMLoad && opcode != LLVMStore) continue;
                LLVMTypeRef type = opcode == LLVMLoad ? LLVMTypeOf(instruction) : LLVMTypeOf(LLVMGetOperand(instruction, 0));
                if (LLVMGetTypeKind(type) != LLVMStructTypeKind && LLVMGetTypeKind(type) != LLVMArrayTypeKind) continue;
                if (LLVMGetVolatile(instruction)) {
                    fprintf(stderr, "volatile aggregate access requires native execution\n");
                    LLVMDisposeBuilder(builder);
                    return 1;
                }
                LLVMPositionBuilderBefore(builder, instruction);
                if (opcode == LLVMLoad)
                    LLVMReplaceAllUsesWith(instruction, interpreter_load(builder, type, LLVMGetOperand(instruction, 0), index_type));
                else interpreter_store(builder, LLVMGetOperand(instruction, 0), LLVMGetOperand(instruction, 1), index_type);
                LLVMInstructionEraseFromParent(instruction);
            }
    LLVMDisposeBuilder(builder);
    return 0;
}

static int abi_scalar(LLVMTypeRef type) {
    const LLVMTypeKind kind = LLVMGetTypeKind(type);
    return kind == LLVMIntegerTypeKind || kind == LLVMFloatTypeKind || kind == LLVMDoubleTypeKind ||
           (kind == LLVMPointerTypeKind && LLVMGetPointerAddressSpace(type) == 0);
}

static int abi_signature(LLVMValueRef function) {
    const LLVMTypeRef type = LLVMGlobalGetValueType(function);
    const LLVMTypeRef result = LLVMGetReturnType(type);
    if (LLVMIsFunctionVarArg(type) || LLVMGetFunctionCallConv(function) != LLVMCCallConv ||
        LLVMGetAttributeCountAtIndex(function, LLVMAttributeReturnIndex) ||
        (LLVMGetTypeKind(result) != LLVMVoidTypeKind && !abi_scalar(result))) return 0;
    unsigned index = 1;
    for (LLVMValueRef parameter = LLVMGetFirstParam(function); parameter; parameter = LLVMGetNextParam(parameter))
        if (!abi_scalar(LLVMTypeOf(parameter)) || LLVMGetAttributeCountAtIndex(function, index++)) return 0;
    return 1;
}

static int abi_info(LLVMContextRef context, LLVMModuleRef module) {
    static const char name[] = ROBIX_INTERNAL_ABI_FLAG;
    const LLVMMetadataRef flag = LLVMGetModuleFlag(module, name, sizeof(name) - 1);
    unsigned version = 0;
    if (flag) {
        char *value = LLVMPrintValueToString(LLVMMetadataAsValue(context, flag));
        if (strncmp(value, "i32 ", 4) == 0 && value[4] >= '0' && value[4] <= '9') {
            char *end;
            unsigned long parsed = strtoul(value + 4, &end, 10);
            if (!*end && parsed <= UINT_MAX) version = (unsigned)parsed;
        }
        LLVMDisposeMessage(value);
    }
    printf("{\"Version\":%u,\"Exports\":{", version);
    int first = 1;
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function)) {
        if (LLVMIsDeclaration(function) || LLVMGetLinkage(function) != LLVMExternalLinkage || !abi_signature(function))
            continue;
        size_t size = 0;
        const char *symbol = LLVMGetValueName2(function, &size);
        if (!size || size > INT_MAX) continue;
        static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$";
        size_t offset = 0;
        while (offset < size && memchr(allowed, symbol[offset], sizeof(allowed) - 1)) ++offset;
        if (offset != size) continue;
        char *type = LLVMPrintTypeToString(LLVMGlobalGetValueType(function));
        printf("%s\"%.*s\":\"%s\"", first ? "" : ",", (int)size, symbol, type);
        LLVMDisposeMessage(type);
        first = 0;
    }
    printf("}}\n");
    return 0;
}

enum { AsyncUnwindTable = 2 };

static void windows_frames(LLVMModuleRef module, LLVMContextRef context, int debug, int arm64) {
    static const char key[] = "frame-pointer";
    static const char probe_size[] = "stack-probe-size";
    unsigned unwind_kind = LLVMGetEnumAttributeKindForName("uwtable", 7);
    unsigned naked_kind = LLVMGetEnumAttributeKindForName("naked", 5);
    LLVMAttributeRef unwind = LLVMCreateEnumAttribute(context, unwind_kind, AsyncUnwindTable);
    const char *frame_kind = debug ? "all" : "non-leaf";
    LLVMAttributeRef frame = LLVMCreateStringAttribute(context, key, sizeof(key) - 1, frame_kind,
                                                      (unsigned)strlen(frame_kind));
    LLVMAttributeRef probe = LLVMCreateStringAttribute(context, probe_size, sizeof(probe_size) - 1, "4096", 4);
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function)) {
        if (LLVMIsDeclaration(function) || LLVMGetFunctionCallConv(function) == LLVMX86INTRCallConv ||
            LLVMGetEnumAttributeAtIndex(function, LLVMAttributeFunctionIndex, naked_kind)) continue;
        if (!LLVMGetEnumAttributeAtIndex(function, LLVMAttributeFunctionIndex, unwind_kind))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, unwind);
        if (!LLVMGetStringAttributeAtIndex(function, LLVMAttributeFunctionIndex, probe_size, sizeof(probe_size) - 1))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, probe);
        if ((debug || arm64) && !LLVMGetStringAttributeAtIndex(function, LLVMAttributeFunctionIndex, key, sizeof(key) - 1))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, frame);
    }
}

static void elf_frames(LLVMModuleRef module, LLVMContextRef context, int bare_metal, int debug, int arm64) {
    static const char flag[] = ROBIX_FREESTANDING_FLAG;
    static const char frame_key[] = "frame-pointer";
    const int freestanding = bare_metal || LLVMGetModuleFlag(module, flag, sizeof(flag) - 1) != NULL;
    const unsigned kind = LLVMGetEnumAttributeKindForName("noredzone", 9);
    const unsigned naked = LLVMGetEnumAttributeKindForName("naked", 5);
    const unsigned unwind_kind = LLVMGetEnumAttributeKindForName("uwtable", 7);
    LLVMAttributeRef attribute = LLVMCreateEnumAttribute(context, kind, 0);
    LLVMAttributeRef frame = LLVMCreateStringAttribute(context, frame_key, sizeof(frame_key) - 1, "all", 3);
    LLVMAttributeRef unwind = LLVMCreateEnumAttribute(context, unwind_kind, AsyncUnwindTable);
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function; function = LLVMGetNextFunction(function)) {
        if (LLVMIsDeclaration(function)) continue;
        const int interrupt = LLVMGetFunctionCallConv(function) == LLVMX86INTRCallConv;
        if (!arm64 && (freestanding || interrupt))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, attribute);
        if (interrupt || LLVMGetEnumAttributeAtIndex(function, LLVMAttributeFunctionIndex, naked)) continue;
        if (debug && !LLVMGetStringAttributeAtIndex(function, LLVMAttributeFunctionIndex, frame_key, sizeof(frame_key) - 1))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, frame);
        if (!freestanding && !LLVMGetEnumAttributeAtIndex(function, LLVMAttributeFunctionIndex, unwind_kind))
            LLVMAddAttributeAtIndex(function, LLVMAttributeFunctionIndex, unwind);
    }
}

int rx_llvm_module(const char *input_path, const char *destination, const RobixLLVMOptions *options, int operation) {
    if (!input_path || operation < RobixLLVMVerify || operation > RobixLLVMAbiInfo ||
        (operation != RobixLLVMVerify && operation != RobixLLVMLayout && operation != RobixLLVMAbiInfo && !destination)) return 1;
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
    if (operation == RobixLLVMAbiInfo && (!*LLVMGetTarget(module) || !*LLVMGetDataLayoutStr(module))) {
        fprintf(stderr, "Target002: binary Robix module requires an explicit target and data layout\n");
        goto done;
    }
    if (prepare_module(module, &target)) goto done;
    if (operation == RobixLLVMEmit || operation == RobixLLVMAssembly) {
        if (options->function_sections && !strstr(target.triple, "-windows-"))
            set_function_sections(module);
        const int arm64_windows = robix_target_triples_equal(target.triple, "aarch64-pc-windows-msvc");
        if (arm64_windows || robix_target_triples_equal(target.triple, "x86_64-pc-windows-msvc"))
            windows_frames(module, context, options->optimization == RobixLLVMUnoptimized, arm64_windows);
        else if (robix_target_triples_equal(target.triple, "x86_64-unknown-linux-gnu"))
            elf_frames(module, context, 0, options->optimization == RobixLLVMUnoptimized, 0);
        else if (robix_target_triples_equal(target.triple, "x86_64-unknown-none-elf"))
            elf_frames(module, context, 1, options->optimization == RobixLLVMUnoptimized, 0);
        else if (robix_target_triples_equal(target.triple, "aarch64-unknown-linux-gnu"))
            elf_frames(module, context, 0, options->optimization == RobixLLVMUnoptimized, 1);
        else if (robix_target_triples_equal(target.triple, "aarch64-none-elf"))
            elf_frames(module, context, 1, options->optimization == RobixLLVMUnoptimized, 1);
    }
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
    else if (operation == RobixLLVMAbiInfo) status = abi_info(context, module);
    else if (operation == RobixLLVMInterpreter) {
        if (interpreter_aggregates(module, context) || LLVMVerifyModule(module, LLVMReturnStatusAction, &error)) goto done;
        LLVMDisposeMessage(error);
        error = NULL;
        status = LLVMPrintModuleToFile(module, destination, &error);
    }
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
    const RobixLLVMOptions options = {NULL, optimization, host_cpu, RobixLLVMPIC, RobixLLVMDefaultCode, NULL, NULL, 0};
    return rx_llvm_module(input_path, destination, &options, destination ? RobixLLVMEmit : RobixLLVMVerify);
}
