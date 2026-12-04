#ifndef ROBIX_LEXER_H
#define ROBIX_LEXER_H

#include "Naming.h"
#include "SourceEncoding.h"
#include "Literal.h"
#include <string>

namespace robix {

enum class TokenKind {
    Identifier, ReservedKeyword, IntegerLiteral, FloatingPointLiteral, StringLiteral, CharacterLiteral,
    Operator, OpenParenthesis, CloseParenthesis, OpenBracket, CloseBracket, OpenBrace, CloseBrace,
    Comma, Colon, Semicolon, Dot, AttributeMarker, StringSegment, InterpolationStart, InterpolationEnd,
    Whitespace, LineComment, BlockComment, InterpolatedStringLiteral, Invalid, EndOfFile
};

struct Lexeme {
    TokenKind kind;
    size_t start, end;
    const char* code = nullptr;
    const char* title = nullptr;
    const char* message = nullptr;

    bool trivia() const {
        return kind == TokenKind::Whitespace || kind == TokenKind::LineComment || kind == TokenKind::BlockComment;
    }
};

inline const char* tokenKindName(TokenKind kind) {
    static const char* const names[] = {
        "Identifier", "ReservedKeyword", "IntegerLiteral", "FloatingPointLiteral", "StringLiteral", "CharacterLiteral",
        "Operator", "OpenParenthesis", "CloseParenthesis", "OpenBracket", "CloseBracket", "OpenBrace", "CloseBrace",
        "Comma", "Colon", "Semicolon", "Dot", "AttributeMarker", "StringSegment", "InterpolationStart", "InterpolationEnd",
        "Whitespace", "LineComment", "BlockComment", "InterpolatedStringLiteral", "Invalid", "EndOfFile"
    };
    static_assert(sizeof names / sizeof *names == static_cast<size_t>(TokenKind::EndOfFile) + 1);
    return names[static_cast<size_t>(kind)];
}

// This list describes the fixed Edition 1 vocabulary. Package syntax still starts as an Identifier.
inline bool reservedKeyword(const std::string& word) {
    return rx_reserved_word(word.c_str());
}

inline unsigned integerBase(const std::string& spelling) {
    if (spelling.size() < 2 || spelling[0] != '0') return 10;
    switch (spelling[1]) {
        case 'x': case 'X': return 16;
        case 'b': case 'B': return 2;
        case 'o': case 'O': return 8;
        default: return 10;
    }
}

inline bool numericDigit(unsigned char byte, unsigned base) {
    if (rx_digit(byte)) return static_cast<unsigned>(byte - '0') < base;
    return base == 16 && ((byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F'));
}

inline Lexeme lex(const std::string& source, size_t start, unsigned nesting = 0) {
    using Kind = TokenKind;
    if (start >= source.size()) return {Kind::EndOfFile, source.size(), source.size()};
    size_t end = start + 1;
    const auto first = static_cast<unsigned char>(source[start]);
    const auto at = [&](size_t index) { return index < source.size() ? static_cast<unsigned char>(source[index]) : 0; };
    const auto token = [&](Kind kind) { return Lexeme{kind, start, end}; };
    const auto invalid = [&](const char* title, const char* message, const char* code = "Syntax003") {
        return Lexeme{Kind::Invalid, start, end, code, title, message};
    };
    const auto space = [](unsigned char byte) { return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r'; };
    if (space(first)) {
        while (space(at(end))) ++end;
        return token(Kind::Whitespace);
    }
    if (first == '/' && at(end) == '/') {
        ++end;
        while (at(end) && at(end) != '\r' && at(end) != '\n') ++end;
        return token(Kind::LineComment);
    }
    if (first == '/' && at(end) == '*') {
        const auto closing = source.find("*/", end + 1);
        if (closing == std::string::npos) {
            end = source.size();
            return invalid("Invalid comment", "unterminated block comment");
        }
        end = closing + 2;
        return token(Kind::BlockComment);
    }
    if (first >= 0x80) {
        uint32_t scalar;
        const auto width = rx_scalar(source.data() + start, source.size() - start, &scalar);
        if (width) end = start + width;
        return invalid("Unsupported source character", "Edition 1 identifiers and tokens outside comments use ASCII", "Encoding004");
    }
    const bool raw = first == 'r' && at(end) == '"';
    const bool interpolated = first == '$' && at(end) == '"';
    if (first == '"' || first == '\'' || raw || interpolated) {
        const bool character = first == '\'';
        const auto quote = character ? '\'' : '"';
        if (raw || interpolated) ++end;
        const bool multiline = !raw && !interpolated && !character && at(end) == '"' && at(end + 1) == '"';
        if (multiline) {
            const auto close = source.find("\"\"\"", end + 2);
            end = close == std::string::npos ? source.size() : close + 3;
            return close == std::string::npos ? invalid("Invalid string literal", "unterminated multiline string") : token(Kind::StringLiteral);
        }
        // Preserve the original spelling of an apostrophe character.
        if (character && at(end) == '\'' && at(end + 1) == '\'') { end += 2; return token(Kind::CharacterLiteral); }
        bool valid = true;
        size_t count = 0;
        while (at(end) && at(end) != quote && at(end) != '\n' && at(end) != '\r') {
            if (interpolated && at(end) == '$' && at(end + 1) == '{') {
                if (nesting >= 64) return invalid("Invalid interpolation", "interpolation nesting limit exceeded");
                end += 2;
                size_t depth = 1;
                while (depth && end < source.size()) {
                    const auto inner = lex(source, end, nesting + 1);
                    end = inner.end;
                    if (inner.kind == Kind::Invalid) return invalid(inner.title, inner.message, inner.code);
                    if (inner.kind == Kind::OpenBrace) ++depth;
                    else if (inner.kind == Kind::CloseBrace) --depth;
                }
                if (depth) return invalid("Invalid interpolation", "unterminated interpolation expression");
                continue;
            }
            uint32_t scalar = 0;
            if (!raw && at(end) == '\\') {
                auto escaped = end;
                if (literalEscape(source, escaped, scalar)) end = escaped;
                else { ++end; valid = false; }
            } else {
                const auto width = rx_scalar(source.data() + end, source.size() - end, &scalar);
                end += width ? width : 1;
                if (!width || (scalar < 32 && !raw)) valid = false;
            }
            if (!character && !scalar) valid = false;
            ++count;
        }
        if (at(end) != quote)
            return invalid(character ? "Invalid character literal" : "Invalid string literal",
                           character ? "unterminated character literal" : "unterminated string");
        ++end;
        if (!valid) return invalid("Invalid literal", "invalid literal escape or character");
        if (character && count != 1)
            return invalid("Invalid character literal", "character literal must contain exactly one Unicode scalar");
        return token(character ? Kind::CharacterLiteral : interpolated ? Kind::InterpolatedStringLiteral : Kind::StringLiteral);
    }
    if (rx_digit(first)) {
        unsigned base = 10;
        if (first == '0') {
            if (at(end) == 'x' || at(end) == 'X') base = 16;
            if (at(end) == 'b' || at(end) == 'B') base = 2;
            if (at(end) == 'o' || at(end) == 'O') base = 8;
        }
        bool valid = true;
        const auto digits = [&](unsigned radix) {
            bool previous = false;
            const auto startDigits = end;
            while (numericDigit(at(end), radix) || at(end) == '_') {
                if (at(end) == '_' && (!previous || !numericDigit(at(end + 1), radix))) valid = false;
                previous = at(end) != '_';
                ++end;
            }
            return previous && end != startDigits;
        };
        auto kind = Kind::IntegerLiteral;
        if (base != 10) {
            ++end;
            if (!digits(base)) valid = false;
            if (base == 16 && at(end) == '.' && numericDigit(at(end + 1), 16)) {
                // A following member name still begins with its own dot token.
                auto candidate = end + 1;
                while (numericDigit(at(candidate), 16) || at(candidate) == '_') ++candidate;
                if (at(candidate) == 'p' || at(candidate) == 'P') {
                    end = candidate + 1;
                    if (at(end) == '+' || at(end) == '-') ++end;
                    digits(10);
                    return invalid("Invalid numeric literal", "hexadecimal floating-point notation is unsupported");
                }
            }
        } else {
            end = start;
            digits(10);
            if (at(end) == '.' && (rx_digit(at(end + 1)) || at(end + 1) == '_')) {
                kind = Kind::FloatingPointLiteral;
                ++end;
                if (!digits(10)) valid = false;
            }
            if (at(end) == 'e' || at(end) == 'E') {
                kind = Kind::FloatingPointLiteral;
                ++end;
                if (at(end) == '-' || at(end) == '+') ++end;
                if (!digits(10)) valid = false;
            }
        }
        if (rx_ident(at(end))) {
            while (rx_ident(at(end))) ++end;
            valid = false;
        }
        if (!valid) return invalid("Invalid numeric literal", "invalid numeric literal or digit separator placement");
        return token(kind);
    }
    if (rx_ident_start(first)) {
        while (rx_ident(at(end))) ++end;
        return token(reservedKeyword(source.substr(start, end - start)) ? Kind::ReservedKeyword : Kind::Identifier);
    }
    switch (first) {
        case '(': return token(Kind::OpenParenthesis);
        case ')': return token(Kind::CloseParenthesis);
        case '[': return token(Kind::OpenBracket);
        case ']': return token(Kind::CloseBracket);
        case '{': return token(Kind::OpenBrace);
        case '}': return token(Kind::CloseBrace);
        case ',': return token(Kind::Comma);
        case ':': return token(Kind::Colon);
        case ';': return token(Kind::Semicolon);
        case '.':
            if (at(end) == '.' && at(end + 1) == '.') {
                end += 2;
                return token(Kind::Operator);
            }
            if (at(end) == '.' && (at(end + 1) == '<' || at(end + 1) == '=')) {
                end += 2;
                return token(Kind::Operator);
            }
            return token(Kind::Dot);
        case '@': return token(Kind::AttributeMarker);
        case '=': case '!':
            if (at(end) == '=' || (first == '=' && at(end) == '>')) ++end;
            return token(Kind::Operator);
        case '+': case '-': case '*': case '/': case '%': case '^': case '&': case '|':
            if (at(end) == '=' || (first == '-' && at(end) == '>') ||
                ((first == '&' || first == '|') && at(end) == first)) ++end;
            return token(Kind::Operator);
        case '<': case '>':
            if (at(end) == '=') ++end;
            return token(Kind::Operator);
        case '?':
            if (at(end) == '?' || at(end) == '.') ++end;
            if (end == start + 2 && at(start + 1) == '?' && at(end) == '=') ++end;
            return token(Kind::Operator);
        case '~':
            return token(Kind::Operator);
        default: return invalid("Invalid token", "unknown source character");
    }
}
}
#endif
