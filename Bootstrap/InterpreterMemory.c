#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* lli on Windows cannot resolve the process C allocator. Interpreted programs
   get a bounded, aligned heap owned by the interpreter process. */
enum { HeapBytes = 1024 * 1024, BlockBytes = 32, Blocks = HeapBytes / BlockBytes };
_Alignas(max_align_t) static unsigned char heap[HeapBytes];
static volatile uint32_t spans[Blocks];

void *rx_interpreter_malloc(size_t bytes) {
    if (!bytes || bytes > HeapBytes) return NULL;
    uint32_t needed = (uint32_t)((bytes + BlockBytes - 1) / BlockBytes);
    for (uint32_t first = 0; first <= Blocks - needed;) {
        uint32_t index = 0;
        while (index < needed && spans[first + index] == 0) ++index;
        if (index == needed) {
            spans[first] = needed;
            for (uint32_t tail = 1; tail < needed; ++tail) spans[first + tail] = UINT32_MAX;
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
}

_Noreturn void rx_interpreter_trap(void) { exit(1); }
