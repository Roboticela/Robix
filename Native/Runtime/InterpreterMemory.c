#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "NativeRuntime.h"

/* lli on Windows cannot resolve the process C allocator. Interpreted programs
   get a bounded, aligned heap owned by the interpreter process. */
enum { HeapBytes = 1024 * 1024, BlockBytes = 32, Blocks = HeapBytes / BlockBytes };
_Alignas(max_align_t) static unsigned char heap[HeapBytes];
static volatile uint32_t spans[Blocks];
static uint32_t live_blocks;

void *rx_interpreter_malloc(size_t bytes) {
    if (!bytes || bytes > HeapBytes) return NULL;
    uint32_t needed = (uint32_t)((bytes + BlockBytes - 1) / BlockBytes);
    if (needed > Blocks - live_blocks) return NULL;
    for (uint32_t first = 0; first <= Blocks - needed;) {
        uint32_t index = 0;
        while (index < needed && spans[first + index] == 0) ++index;
        if (index == needed) {
            spans[first] = needed;
            for (uint32_t tail = 1; tail < needed; ++tail) spans[first + tail] = UINT32_MAX;
            live_blocks += needed;
            return heap + first * BlockBytes;
        }
        first += index + 1;
    }
    return NULL;
}

void rx_interpreter_free(void *address) {
    if (!address) return;
    const uintptr_t offset = (uintptr_t)address - (uintptr_t)heap;
    if (offset >= HeapBytes || offset % BlockBytes) return;
    const uint32_t first = (uint32_t)(offset / BlockBytes);
    const uint32_t length = spans[first];
    if (!length || length == UINT32_MAX) return;
    for (uint32_t index = 0; index < length; ++index) spans[first + index] = 0;
    live_blocks -= length;
}

_Noreturn void rx_interpreter_trap(void) { exit(1); }
_Noreturn void rx_interpreter_unhandled_exit(int status) { exit(status); }

/* lli resolves printf directly. The Windows stdio header can substitute CRT
   helpers that are unavailable in interpreted code. */
extern int printf(const char *format, ...);
extern int scanf(const char *format, ...);
void rx_SessionPrint(int32_t value) { printf("%d\n", (int)value); }

#include "RuntimeDiagnostic.h"

extern const char *const rx_interpreter_report_token;

void rx_interpreter_record(const char *check, const char *file, uint32_t line, uint32_t column,
                           const RobixTraceFrame *frame) {
    printf("\nRobixFatal:%s\t%s\t%s\t%u\t%u\t%s\n", rx_interpreter_report_token,
           rx_runtime_code(check), file, line, column, check);
    for (unsigned depth = 0; frame && depth < 32; ++depth, frame = frame->previous)
        printf("RobixFrame\t%s\t%u\t%u\t%s\n", frame->file, frame->line, frame->column, frame->function);
    printf("RobixTraceEnd:%s\n", rx_interpreter_report_token);
}

#include "ExitReport.h"

void rx_interpreter_exit_start(unsigned settings) { (void)settings; }
static const char *const *environment;

void rx_interpreter_set_environment(const char *const *entries) { environment = entries; }

static unsigned char environment_character(unsigned char ch) {
#ifdef _WIN32
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 'A';
#endif
    return ch;
}

const char *rx_interpreter_environment_value(const char *name) {
    if (!environment || !*name) return NULL;
    for (const char *const *entry = environment; *entry; ++entry) {
        const char *key = name;
        const char *current = *entry;
        while (*key && *current && *current != '=' &&
               environment_character(*key) == environment_character(*current)) {
            ++key;
            ++current;
        }
        if (!*key && *current == '=') return current + 1;
    }
    return NULL;
}

/* The interpreter driver validates streams before handing them to lli. */
int rx_interpreter_hosted_start(unsigned streams) { (void)streams; return 0; }
int rx_interpreter_read_standard_character(void) {
    unsigned char ch;
    return scanf("%c", &ch) == 1 ? ch : -1;
}
int rx_interpreter_write_standard_text(const char *text) {
    int written = 0;
    while (*text) {
        char part[1024];
        unsigned i = 0;
        while (*text && i < sizeof(part) - 1) part[i++] = *text++;
        part[i] = '\0';
        if (printf("%s", part) < 0) return -1;
        written += i;
    }
    return written;
}
void rx_interpreter_exit_silent(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)code; (void)name; (void)message; (void)settings;
}
void rx_interpreter_exit_record(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)settings;
    printf("\nRobixExit:%s\t%u\t%s\t%s\n", rx_interpreter_report_token, code, name, message);
}
