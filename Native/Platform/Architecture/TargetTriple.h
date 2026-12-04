#ifndef ROBIX_TARGET_TRIPLE_H
#define ROBIX_TARGET_TRIPLE_H

#include <string.h>

#if defined(_M_X64) || defined(__x86_64__)
#define ROBIX_TRIPLE_ARCH "x86_64"
#elif defined(_M_ARM64) || defined(__aarch64__)
#define ROBIX_TRIPLE_ARCH "aarch64"
#else
#define ROBIX_TRIPLE_ARCH "unknown"
#endif

#ifdef _WIN32
#define ROBIX_PROCESS_TRIPLE ROBIX_TRIPLE_ARCH "-pc-windows-msvc"
#elif defined(__linux__)
#define ROBIX_PROCESS_TRIPLE ROBIX_TRIPLE_ARCH "-unknown-linux-gnu"
#else
#define ROBIX_PROCESS_TRIPLE ROBIX_TRIPLE_ARCH "-unknown-unknown-unknown"
#endif

static inline size_t robix_triple_parts(const char *value, const char **part, size_t *size) {
    size_t count = 0;
    do {
        if (count == 4 || !*value) return 0;
        part[count] = value;
        const char *end = strchr(value, '-');
        size[count] = end ? (size_t)(end - value) : strlen(value);
        if (!size[count]) return 0;
        for (size_t index = 0; index < size[count]; ++index) {
            const char ch = value[index];
            if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '_')) return 0;
        }
        ++count;
        value = end ? end + 1 : NULL;
    } while (value);
    return count >= 3 ? count : 0;
}

static inline int robix_triple_part(const char *part, size_t size, const char *expected) {
    return size == strlen(expected) && !strncmp(part, expected, size);
}

static inline int robix_target_triples_equal(const char *value, const char *canonical) {
    const char *input[4], *target[4];
    size_t sizes[4], expected[4];
    size_t count = robix_triple_parts(value, input, sizes);
    size_t target_count = robix_triple_parts(canonical, target, expected);
    if (!count || !target_count) return 0;

    int same_arch = sizes[0] == expected[0] && !strncmp(input[0], target[0], sizes[0]);
    if (!same_arch &&
        !(robix_triple_part(target[0], expected[0], "x86_64") && robix_triple_part(input[0], sizes[0], "amd64")) &&
        !(robix_triple_part(target[0], expected[0], "aarch64") && robix_triple_part(input[0], sizes[0], "arm64"))) return 0;

    size_t system = count - 2;
    /* LLVM also normalizes aarch64-none-elf with none in the vendor position. */
    if (count == 4 && robix_triple_part(target[0], expected[0], "aarch64") &&
        robix_triple_part(input[1], sizes[1], "none") && robix_triple_part(input[2], sizes[2], "unknown") &&
        robix_triple_part(input[3], sizes[3], "elf")) system = 1;
    if (sizes[system] != expected[target_count - 2] ||
        strncmp(input[system], target[target_count - 2], sizes[system])) return 0;

    const char *environment = input[count - 1];
    const char *required = target[target_count - 1];
    if (!strcmp(environment, required)) return 1;
    if (strcmp(required, "msvc") || strncmp(environment, "msvc", 4)) return 0;
    const char *version = environment + 4;
    do {
        if (*version < '0' || *version > '9') return 0;
        do { ++version; } while (*version >= '0' && *version <= '9');
        if (!*version) return 1;
    } while (*version++ == '.');
    return 0;
}

static inline int robix_matches_process_triple(const char *triple) {
    return robix_target_triples_equal(triple, ROBIX_PROCESS_TRIPLE);
}

#endif
