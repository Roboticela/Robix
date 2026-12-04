#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#elif defined(__unix__) || defined(__APPLE__)
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include <sys/mman.h>
#include <unistd.h>
#endif

#include "ExitCode.h"
#include "ExitReport.h"
#include "Kernel.h"
#include "Naming.h"
#include "SourceEncoding.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct Text {
    struct Text *next;
    char *bytes;
    size_t size, capacity;
} Text;
static Text *allocated;
static unsigned long serial;
static void release_text(void) {
    while (allocated) {
        Text *next = allocated->next;
        free(allocated->bytes);
        free(allocated);
        allocated = next;
    }
}
int32_t rx_Fail(void *message) {
    fprintf(stderr, "Robix: %s\n", (char *)message);
    exit(1);
}
void *rx_NewText(void) {
    Text *t = calloc(1, sizeof *t);
    if (!t) rx_Fail("out of memory");
    if (!allocated && atexit(release_text)) rx_Fail("cannot register cleanup");
    t->next = allocated;
    allocated = t;
    return t;
}
int32_t rx_AppendByte(void *handle, int32_t byte) {
    Text *t = handle;
    if (t->size + 1 >= t->capacity) {
        if (t->capacity > SIZE_MAX / 2) rx_Fail("text too large");
        size_t capacity = t->capacity ? t->capacity * 2 : 32;
        char *data = realloc(t->bytes, capacity);
        if (!data) rx_Fail("out of memory");
        t->bytes = data;
        t->capacity = capacity;
    }
    t->bytes[t->size++] = (char)byte;
    t->bytes[t->size] = 0;
    return 0;
}
void *rx_FinishText(void *handle) {
    Text *t = handle;
    return t->bytes ? t->bytes : "";
}
static char *frontend_source;
static size_t frontend_position;
static void release_source(void) { free(frontend_source); }
static void source_error(const char *path, size_t offset, const char *code, const char *reason) {
    size_t line = 1, column = 1;
    for (size_t index = rx_bom(frontend_source, offset); index < offset; ++index) {
        const unsigned char byte = (unsigned char)frontend_source[index];
        if (byte == '\n') { ++line; column = 1; }
        else if (byte != '\r' && (byte & 0xc0) != 0x80) ++column;
    }
    fprintf(stderr, "%s:%zu:%zu: error [%s] %s (byte %zu)\n", path, line, column, code, reason, offset);
    exit(1);
}

int32_t rx_PrepareSource(void) {
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1) rx_Fail("cannot read source as binary");
#endif
    size_t size=0, capacity=4096;
    frontend_source=rx_resize(NULL,capacity);
    if (atexit(release_source)) rx_Fail("cannot register input cleanup");
    int c;
    while ((c=getchar())!=EOF) {
        if (size+1==capacity) { capacity*=2; frontend_source=rx_resize(frontend_source,capacity); }
        frontend_source[size++]=(char)c;
    }
    if (ferror(stdin)) rx_Fail("input failure");
    frontend_source[size]=0;
    const char *path=getenv("ROBIX_SOURCE_PATH");
    const char *label = path ? path : "<stdin>";
    size_t offset, width;
    const char *reason = rx_source_encoding(frontend_source, size, &offset, &width);
    if (reason) source_error(label, offset, "Encoding001", reason);
    if (path) {
        rx_filename(path);
        const char *projects=getenv("ROBIX_PROJECT_MANIFESTS");
        if(projects) {
            char *copy=rx_resize(NULL,strlen(projects)+1);
            memcpy(copy,projects,strlen(projects)+1);
            char *entry=copy;
            while(*entry) {
                char *end=strchr(entry,10);
                if(end) *end=0;
                rx_project(path,entry);
                if(!end) break;
                entry=end+1;
            }
            free(copy);
        }
    }
    rx_scan_names(frontend_source,label);
    frontend_position = rx_bom(frontend_source, size);
    int quote = 0;
    for (size_t index = frontend_position; index < size;) {
        unsigned char byte = (unsigned char)frontend_source[index];
        if (!quote && byte == '/' && (frontend_source[index + 1] == '/' || frontend_source[index + 1] == '*')) {
            const size_t start = index;
            const int block = frontend_source[index + 1] == '*';
            index += 2;
            while (index < size && (block ? !(frontend_source[index] == '*' && frontend_source[index + 1] == '/') :
                                    frontend_source[index] != '\n')) ++index;
            if (block) {
                if (index == size) source_error(label, start, "Syntax003", "unterminated block comment");
                index += 2;
            }
            for (size_t cursor = start; cursor < index; ++cursor)
                if (frontend_source[cursor] != '\n' && frontend_source[cursor] != '\r') frontend_source[cursor] = ' ';
            continue;
        }
        if (byte >= 0x80) source_error(label, index, "Encoding004", "Edition 1 tokens outside comments use ASCII");
        if (byte == quote) quote = 0;
        else if (!quote && (byte == '"' || byte == 39)) quote = byte;
        ++index;
    }
    return 0;
}
int32_t rx_ReadByte(void) {
    if (frontend_source) return frontend_source[frontend_position] ? (unsigned char)frontend_source[frontend_position++] : EOF;
    int c = getchar();
    if (c == EOF && ferror(stdin)) rx_Fail("input failure");
    return c;
}
int32_t rx_PeekByte(void) {
    if (frontend_source) return frontend_source[frontend_position] ? (unsigned char)frontend_source[frontend_position] : EOF;
    int c = rx_ReadByte();
    if (c != EOF && ungetc(c, stdin) == EOF) rx_Fail("input failure");
    return c;
}
int32_t rx_WriteByte(int32_t c) {
    if (putchar(c) == EOF) rx_Fail("output failure");
    return 0;
}
int32_t rx_WriteText(void *s) {
    if (fputs(s, stdout) == EOF) rx_Fail("output failure");
    return 0;
}
_Bool rx_Same(void *a, void *b) { return strcmp(a,b) == 0; }
_Bool rx_Between(int32_t c, int32_t low, int32_t high) { return low <= c && c <= high; }
int32_t rx_FirstByte(void *s) { return *(unsigned char *)s; }
void *rx_FreshName(void) {
    char digits[32];
    snprintf(digits, sizeof digits, "tmp%lu", serial++);
    Text *t = rx_NewText();
    for (const char *p = digits; *p; ++p) rx_AppendByte(t,*p);
    return rx_FinishText(t);
}
int32_t rx_AppendText(void *buffer, void *suffix) {
    for (const unsigned char *p = suffix; *p; ++p) rx_AppendByte(buffer, *p);
    return 0;
}
int32_t rx_Length(void *text) {
    size_t length = strlen(text);
    if (length > INT32_MAX) rx_Fail("text too large");
    return (int32_t)length;
}
_Bool rx_After(void *a, void *b) { return strcmp(a,b) > 0; }

_Bool rx_IsKernelPrimitive(void *name) {
    return rx_kernel_primitive((const char *)name);
}

_Bool rx_IsReservedWord(void *name) {
    return !strcmp((const char *)name, "_") || rx_reserved_word((const char *)name);
}

/* Scope-owned fixed-capacity groups. Pool tickets are never reused, even
   when the backing slot is recycled. Arena/region tickets remain live until
   the whole group is released. */
typedef struct MemorySlot {
    int32_t ticket;
    int32_t value;
} MemorySlot;

typedef struct MemoryGroup {
    int32_t capacity;
    int32_t next;
    int32_t mode;
    int32_t count;
    int32_t peak;
    MemorySlot slots[];
} MemoryGroup;

void rx_mem_group_reset(void *handle) {
    MemoryGroup *group = handle;
    // Volatile preserves a portable interpreter loop without a libc memset.
    volatile MemorySlot *slots = group->slots;
    for (int32_t index = 0; index < group->capacity; ++index) slots[index].ticket = 0;
    group->count = 0;
}

void *rx_mem_group(int32_t capacity, int32_t mode) {
    if (capacity <= 0 || (size_t)capacity > (SIZE_MAX - sizeof(MemoryGroup)) / sizeof(MemorySlot))
        return NULL;
    MemoryGroup *group = malloc(sizeof *group + (size_t)capacity * sizeof(MemorySlot));
    if (group) {
        group->capacity = capacity;
        group->next = 1;
        group->mode = mode;
        group->peak = 0;
        rx_mem_group_reset(group);
    }
    return group;
}

static MemorySlot *oldest_slot(MemoryGroup *group) {
    MemorySlot *oldest = NULL;
    for (int32_t index = 0; index < group->capacity; ++index) {
        MemorySlot *slot = &group->slots[index];
        if (slot->ticket && (!oldest || slot->ticket < oldest->ticket)) oldest = slot;
    }
    return oldest;
}

int32_t rx_mem_group_add(void *handle, int32_t value) {
    MemoryGroup *group = handle;
    if (group->next == INT32_MAX) return 0;
    for (int32_t index = 0; index < group->capacity; ++index) {
        if (group->slots[index].ticket) continue;
        group->slots[index].value = value;
        if (++group->count > group->peak) group->peak = group->count;
        return group->slots[index].ticket = group->next++;
    }
    if (group->mode == 2) {
        MemorySlot *slot = oldest_slot(group);
        slot->value = value;
        return slot->ticket = group->next++;
    }
    return 0;
}

_Bool rx_mem_queue_offer(void *handle, int32_t value) {
    return rx_mem_group_add(handle, value) != 0;
}

uint64_t rx_mem_queue_take(void *handle) {
    MemoryGroup *group = handle;
    MemorySlot *slot = oldest_slot(group);
    if (!slot) return UINT64_C(4294967296);
    slot->ticket = 0;
    --group->count;
    return (uint32_t)slot->value;
}

static MemorySlot *memory_slot(MemoryGroup *group, int32_t ticket) {
    if (ticket <= 0) return NULL;
    for (int32_t index = 0; index < group->capacity; ++index)
        if (group->slots[index].ticket == ticket) return &group->slots[index];
    return NULL;
}

uint64_t rx_mem_group_read(void *handle, int32_t ticket) {
    const MemorySlot *slot = memory_slot(handle, ticket);
    return slot ? (uint32_t)slot->value : UINT64_C(4294967296);
}

_Bool rx_mem_group_remove(void *handle, int32_t ticket) {
    MemoryGroup *group = handle;
    if (group->mode != 1 && group->mode != 2) return 0;
    MemorySlot *slot = memory_slot(group, ticket);
    if (!slot) return 0;
    slot->ticket = 0;
    --group->count;
    return 1;
}

void rx_mem_drop_group(void *group) { free(group); }

typedef struct OwnedStack {
    int32_t capacity;
    int32_t count;
    int32_t peak;
    void *cells[];
} OwnedStack;

void *rx_mem_owned_stack(int32_t capacity) {
    if (capacity <= 0 || (size_t)capacity > (SIZE_MAX - sizeof(OwnedStack)) / sizeof(void *))
        return NULL;
    OwnedStack *stack = malloc(sizeof *stack + (size_t)capacity * sizeof(void *));
    if (stack) {
        stack->capacity = capacity;
        stack->count = 0;
        stack->peak = 0;
    }
    return stack;
}

_Bool rx_mem_owned_push(void *handle, void *cell) {
    OwnedStack *stack = handle;
    if (stack->count == stack->capacity) return 0;
    stack->cells[stack->count++] = cell;
    if (stack->count > stack->peak) stack->peak = stack->count;
    return 1;
}

void *rx_mem_owned_pop(void *handle) {
    OwnedStack *stack = handle;
    if (!stack->count) return NULL;
    return stack->cells[--stack->count];
}

void rx_mem_drop_owned_stack(void *handle) {
    OwnedStack *stack = handle;
    while (stack->count) free(stack->cells[--stack->count]);
    free(stack);
}

uint64_t rx_mem_owned_live_bytes(void *handle) {
    return (uint64_t)((OwnedStack *)handle)->count * sizeof(int32_t);
}

uint64_t rx_mem_owned_peak_live_bytes(void *handle) {
    return (uint64_t)((OwnedStack *)handle)->peak * sizeof(int32_t);
}

uint64_t rx_mem_owned_reserved_bytes(void *handle) {
    const OwnedStack *stack = handle;
    return sizeof *stack + (uint64_t)stack->capacity * sizeof(void *) + rx_mem_owned_live_bytes(handle);
}

/* The weak count includes one implicit weak reference while strong owners
   exist. Both counts are local to the current single-threaded runtime. */
typedef struct SharedCell {
    size_t strong;
    size_t weak;
    int32_t value;
} SharedCell;

void *rx_mem_share(int32_t value) {
    SharedCell *cell = malloc(sizeof *cell);
    if (cell) {
        cell->strong = 1;
        cell->weak = 1;
        cell->value = value;
    }
    return cell;
}

void *rx_mem_weak(void *handle) {
    SharedCell *cell = handle;
    if (cell->weak == SIZE_MAX) return NULL;
    ++cell->weak;
    return cell;
}

void *rx_mem_lock(void *handle) {
    SharedCell *cell = handle;
    if (!cell->strong || cell->strong == SIZE_MAX) return NULL;
    ++cell->strong;
    return cell;
}

_Bool rx_mem_alive(void *handle) { return ((SharedCell *)handle)->strong != 0; }
int32_t rx_mem_shared_value(void *handle) { return ((SharedCell *)handle)->value; }

void rx_mem_drop_weak(void *handle) {
    SharedCell *cell = handle;
    if (!--cell->weak) free(cell);
}

void rx_mem_drop_shared(void *handle) {
    SharedCell *cell = handle;
    if (!--cell->strong) rx_mem_drop_weak(cell);
}

uint64_t rx_mem_group_live_bytes(void *handle) {
    return (uint64_t)((MemoryGroup *)handle)->count * sizeof(int32_t);
}

uint64_t rx_mem_group_peak_live_bytes(void *handle) {
    return (uint64_t)((MemoryGroup *)handle)->peak * sizeof(int32_t);
}

uint64_t rx_mem_group_reserved_bytes(void *handle) {
    const MemoryGroup *group = handle;
    return sizeof *group + (uint64_t)group->capacity * sizeof(MemorySlot);
}

/* The OS locks the CPU pages. A device driver still owns DMA mapping,
   cache synchronization, and completion before it returns to Robix. */
typedef struct PinnedMemory {
    void *address;
    size_t bytes;
} PinnedMemory;

void *rx_mem_pin(size_t bytes) {
#if defined(_WIN32) || defined(__unix__) || defined(__APPLE__)
    PinnedMemory *memory = malloc(sizeof *memory);
    if (!memory) return NULL;
#if defined(_WIN32)
    void *address = VirtualAlloc(NULL, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (address && !VirtualLock(address, bytes)) {
        VirtualFree(address, 0, MEM_RELEASE);
        address = NULL;
    }
#else
    void *address = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (address == MAP_FAILED) address = NULL;
    if (address && mlock(address, bytes)) {
        munmap(address, bytes);
        address = NULL;
    }
#endif
    if (!address) { free(memory); return NULL; }
    memory->address = address;
    memory->bytes = bytes;
    return memory;
#else
    (void)bytes;
    return NULL;
#endif
}

void *rx_mem_pinned_data(void *handle) { return ((PinnedMemory *)handle)->address; }

void rx_mem_unpin(void *handle) {
    PinnedMemory *memory = handle;
#if defined(_WIN32)
    VirtualUnlock(memory->address, memory->bytes);
    VirtualFree(memory->address, 0, MEM_RELEASE);
#elif defined(__unix__) || defined(__APPLE__)
    munlock(memory->address, memory->bytes);
    munmap(memory->address, memory->bytes);
#endif
    free(memory);
}
#include "RuntimeDiagnostic.h"

#define RX_NATIVE_TRACE(...) fprintf(stderr, __VA_ARGS__)
void rx_RobixFatal(const char *check, const char *file, uint32_t line, uint32_t column,
                   const RobixTraceFrame *frame) {
    RX_RUNTIME_RENDER(RX_NATIVE_TRACE);
}

static uint64_t exit_started;

static uint64_t exit_milliseconds(void) {
#if defined(_WIN32)
    LARGE_INTEGER ticks, frequency;
    if (!QueryPerformanceCounter(&ticks) || !QueryPerformanceFrequency(&frequency)) return 0;
    return (uint64_t)(ticks.QuadPart / frequency.QuadPart) * 1000u +
           (uint64_t)(ticks.QuadPart % frequency.QuadPart) * 1000u / (uint64_t)frequency.QuadPart;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
#endif
}

static unsigned exit_options(unsigned settings) {
    const char *report = getenv("ROBIX_EXIT_REPORT");
    const char *timing = getenv("ROBIX_EXIT_TIME");
    const char *color = getenv("ROBIX_COLOR");
    if (report) {
        if (!strcmp(report, "Auto")) settings &= ~RobixExitModeMask;
        else if (!strcmp(report, "Always")) settings = (settings & ~RobixExitModeMask) | RobixExitAlways;
        else if (!strcmp(report, "Never")) settings = (settings & ~RobixExitModeMask) | RobixExitNever;
    }
    if (timing) {
        if (!strcmp(timing, "Always")) settings |= RobixExitTime;
        else if (!strcmp(timing, "Never")) settings &= ~RobixExitTime;
    }
    if (color) {
        const unsigned mask = RobixExitColorAlways | RobixExitColorNever;
        if (!strcmp(color, "Auto")) settings &= ~mask;
        else if (!strcmp(color, "Always")) settings = (settings & ~mask) | RobixExitColorAlways;
        else if (!strcmp(color, "Never")) settings = (settings & ~mask) | RobixExitColorNever;
    }
    return settings;
}

static int exit_console(void) {
#if defined(_WIN32)
    DWORD mode;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) &&
           GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode);
#else
    return isatty(STDOUT_FILENO) && isatty(STDERR_FILENO);
#endif
}

void rx_RobixExitStart(unsigned settings) {
    if (exit_options(settings) & RobixExitTime) exit_started = exit_milliseconds();
}

void rx_RobixExit(unsigned code, const char *name, const char *message, unsigned settings) {
    settings = exit_options(settings);
    const unsigned mode = settings & RobixExitModeMask;
    const int console = exit_console();
    if (mode == RobixExitNever || (mode == RobixExitAuto && !console)) return;
    const int color = (settings & RobixExitColorAlways) ||
        (console && !(settings & RobixExitColorNever) && !getenv("NO_COLOR"));
#if defined(_WIN32)
    if (color) {
        DWORD previous;
        const HANDLE stream = GetStdHandle(STD_ERROR_HANDLE);
        if (GetConsoleMode(stream, &previous))
            SetConsoleMode(stream, previous | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
    if (color) fprintf(stderr, ROBIX_EXIT_COLOR, code ? "\x1b[91m" : "\x1b[92m", name, code, message);
    else fprintf(stderr, ROBIX_EXIT_PLAIN, name, code, message);
    if ((settings & RobixExitTime) && exit_started) {
        const uint64_t finish = exit_milliseconds();
        if (finish >= exit_started)
            fprintf(stderr, "Elapsed %llu ms\n", (unsigned long long)(finish - exit_started));
    }
}
