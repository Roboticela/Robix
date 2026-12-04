#ifndef ROBIX_SOURCE_ENCODING_H
#define ROBIX_SOURCE_ENCODING_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static size_t rx_bom(const char *source, size_t size) {
    return size >= 3 && !memcmp(source, "\xef\xbb\xbf", 3) ? 3 : 0;
}

static size_t rx_scalar(const char *source, size_t size, uint32_t *value) {
    if (!size) return 0;
    const unsigned first = (unsigned char)source[0];
    if (first < 0x80) { *value = first; return 1; }
    const size_t width = first >= 0xc2 && first <= 0xdf ? 2 : first >= 0xe0 && first <= 0xef ? 3 :
                         first >= 0xf0 && first <= 0xf4 ? 4 : 0;
    if (!width || width > size) return 0;
    uint32_t code = first & (0x7f >> width);
    for (size_t index = 1; index < width; ++index) {
        const unsigned byte = (unsigned char)source[index];
        if ((byte & 0xc0) != 0x80) return 0;
        code = (code << 6) | (byte & 0x3f);
    }
    if ((width == 3 && code < 0x800) || (width == 4 && code < 0x10000) ||
        (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return 0;
    *value = code;
    return width;
}

static int rx_forbidden_scalar(uint32_t code) {
    return (code < 32 && code != '\t' && code != '\n' && code != '\r') ||
        (code >= 0x7f && code <= 0x9f) || code == 0xad || code == 0x34f || code == 0x61c ||
        (code >= 0x115f && code <= 0x1160) || (code >= 0x17b4 && code <= 0x17b5) ||
        (code >= 0x180b && code <= 0x180f) || (code >= 0x200b && code <= 0x200f) ||
        (code >= 0x2028 && code <= 0x202e) || (code >= 0x2060 && code <= 0x206f) || code == 0x3164 ||
        (code >= 0xfe00 && code <= 0xfe0f) || code == 0xfeff || code == 0xffa0 ||
        (code >= 0xfff9 && code <= 0xfffb) || (code >= 0x1bca0 && code <= 0x1bca3) ||
        (code >= 0x1d173 && code <= 0x1d17a) || (code >= 0xe0000 && code <= 0xe0fff) ||
        (code >= 0xfdd0 && code <= 0xfdef) || (code & 0xffff) >= 0xfffe;
}

static const char *rx_source_encoding(const char *source, size_t size, size_t *offset, size_t *width) {
    *offset = rx_bom(source, size);
    while (*offset < size) {
        uint32_t code = 0;
        *width = rx_scalar(source + *offset, size - *offset, &code);
        if (!*width) { *width = 1; return "invalid UTF-8 sequence"; }
        if (code == '\r' && (*offset + 1 == size || source[*offset + 1] != '\n'))
            return "isolated carriage return; use LF or CRLF";
        if (rx_forbidden_scalar(code)) return "disallowed control, invisible character, or noncharacter";
        *offset += *width;
    }
    return NULL;
}
#endif
