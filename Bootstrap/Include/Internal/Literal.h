#ifndef ROBIX_LITERAL_H
#define ROBIX_LITERAL_H

#include "SourceEncoding.h"
#include <string>

namespace robix {
inline void appendScalar(std::string& bytes, uint32_t scalar) {
    if (scalar < 0x80) { bytes += static_cast<char>(scalar); return; }
    const unsigned width = scalar < 0x800 ? 2 : scalar < 0x10000 ? 3 : 4;
    const unsigned prefix = width == 2 ? 0xc0 : width == 3 ? 0xe0 : 0xf0;
    bytes += static_cast<char>(prefix | (scalar >> (6 * (width - 1))));
    for (unsigned index = width - 1; index; --index)
        bytes += static_cast<char>(0x80 | ((scalar >> (6 * (index - 1))) & 0x3f));
}

inline int hexValue(unsigned char byte) {
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F') return byte - 'A' + 10;
    return -1;
}

// The cursor starts at the backslash and advances past one complete escape.
inline bool literalEscape(const std::string& source, size_t& cursor, uint32_t& scalar) {
    if (++cursor >= source.size()) return false;
    const auto byte = source[cursor++];
    switch (byte) {
        case '\\': case '"': case '\'': case '$': scalar = byte; return true;
        case 'n': scalar = '\n'; return true;
        case 'r': scalar = '\r'; return true;
        case 't': scalar = '\t'; return true;
        case '0': scalar = 0; return true;
        case 'x': {
            if (source.size() - cursor < 2) return false;
            const auto a = hexValue(source[cursor]), b = hexValue(source[cursor + 1]);
            if (a < 0 || b < 0) return false;
            cursor += 2;
            scalar = static_cast<uint32_t>(16 * a + b);
            return true;
        }
        case 'u': {
            if (cursor == source.size() || source[cursor] != '{') return false;
            ++cursor;
            size_t count = 0;
            scalar = 0;
            while (cursor < source.size() && hexValue(source[cursor]) >= 0) {
                if (++count > 6) return false;
                scalar = 16 * scalar + static_cast<uint32_t>(hexValue(source[cursor++]));
            }
            if (!count || cursor == source.size() || source[cursor] != '}') return false;
            ++cursor;
            return scalar <= 0x10ffff && (scalar < 0xd800 || scalar > 0xdfff);
        }
        default: return false;
    }
}
}
#endif
