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

/* lli resolves printf directly. The Windows stdio header can substitute CRT
   helpers that are unavailable in interpreted code. */
extern int printf(const char *format, ...);
void rx_SessionPrint(int32_t value) { printf("%d\n", (int)value); }

#include "RuntimeDiagnostic.h"

void rx_interpreter_diagnostic(const char *check, const char *file, uint32_t line, uint32_t column,
                               const RobixTraceFrame *frame) {
    RX_RUNTIME_RENDER(printf);
}

void rx_interpreter_record(const char *check, const char *file, uint32_t line, uint32_t column,
                           const RobixTraceFrame *frame) {
    printf("\nRobixFatal\t%s\t%s\t%u\t%u\t%s\n", rx_runtime_code(check), file, line, column, check);
    for (unsigned depth = 0; frame && depth < 32; ++depth, frame = frame->previous)
        printf("RobixFrame\t%s\t%u\t%u\t%s\n", frame->file, frame->line, frame->column, frame->function);
    printf("RobixTraceEnd\t%u\n", 0u);
}

#include "ExitReport.h"

void rx_interpreter_exit_start(unsigned settings) { (void)settings; }
void rx_interpreter_exit_silent(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)code; (void)name; (void)message; (void)settings;
}
void rx_interpreter_exit_plain(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)settings;
    printf(ROBIX_EXIT_PLAIN, name, code, message);
}
void rx_interpreter_exit_color(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)settings;
    printf(ROBIX_EXIT_COLOR, code ? "\x1b[91m" : "\x1b[92m", name, code, message);
}
void rx_interpreter_exit_record(unsigned code, const char *name, const char *message, unsigned settings) {
    (void)settings;
    printf("\nRobixExit\t%u\t%s\t%s\n", code, name, message);
}
