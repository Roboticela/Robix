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
int32_t rx_ReadByte(void) {
    int c = getchar();
    if (c == EOF && ferror(stdin)) rx_Fail("input failure");
    return c;
}
int32_t rx_PeekByte(void) {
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
