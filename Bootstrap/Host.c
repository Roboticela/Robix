#include "Kernel.h"
#include "Naming.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
int32_t rx_PrepareSource(void) {
    size_t size=0, capacity=4096;
    frontend_source=rx_resize(NULL,capacity);
    if (atexit(release_source)) rx_Fail("cannot register input cleanup");
    int c;
    while ((c=getchar())!=EOF) {
        if (!c) rx_Fail("NUL byte in source");
        if (size+1==capacity) { capacity*=2; frontend_source=rx_resize(frontend_source,capacity); }
        frontend_source[size++]=(char)c;
    }
    if (ferror(stdin)) rx_Fail("input failure");
    frontend_source[size]=0;
    const char *path=getenv("ROBIX_SOURCE_PATH");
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
    rx_scan_names(frontend_source,path?path:"<stdin>");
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
    return rx_reserved_word((const char *)name);
}
