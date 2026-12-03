#ifndef ROBIX_LEXER_H
#define ROBIX_LEXER_H

#include "Naming.h"
#include "SourceEncoding.h"
#include <string>

namespace robix {

enum class TokenKind {
    Identifier, ReservedKeyword, IntegerLiteral, FloatingPointLiteral, StringLiteral, CharacterLiteral,
    Operator, OpenParenthesis, CloseParenthesis, OpenBracket, CloseBracket, OpenBrace, CloseBrace,
    Comma, Colon, Semicolon, Dot, AttributeMarker, StringSegment, InterpolationStart, InterpolationEnd,
    Whitespace, LineComment, BlockComment, Invalid, EndOfFile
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
        "Whitespace", "LineComment", "BlockComment", "Invalid", "EndOfFile"
    };
    static_assert(sizeof names / sizeof *names == static_cast<size_t>(TokenKind::EndOfFile) + 1);
    return names[static_cast<size_t>(kind)];
}

// This list describes the fixed Edition 1 vocabulary. Package syntax still starts as an Identifier.
inline bool reservedKeyword(const std::string& word) {
    const auto spelling = rx_keyword(word.c_str());
    if (spelling && word == spelling) return true;
    return word == "Overload" || word == "Syntax" || word == "Permit" || word == "Section" ||
           word == "AssemblyContract" || word == "DmaContract" || word == "Interrupt" || word == "Allocator" ||
           word == "MemoryEffect" || word == "MemoryBudget" || word == "GrowthRisk" || word == "ScopeBudget";
}

inline Lexeme lex(const std::string& source, size_t start) {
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
    if (first == '"' || first == '\'') {
        if (first == '\'' && at(end) >= 32 && at(end) <= 126 && at(end + 1) == '\'') {
            end += 2;
            return token(Kind::CharacterLiteral);
        }
        const auto contents = end;
        bool valid = true;
        while (at(end) && at(end) != first && at(end) != '\n' && at(end) != '\r') {
            const auto byte = at(end++);
            if (byte < 32 || byte > 126 || (first == '"' && byte == '\\')) valid = false;
        }
        const bool closed = at(end) == first;
        const auto length = end - contents;
        if (closed) ++end;
        if (first == '\'') {
            if (!valid || !closed || length != 1)
                return invalid("Invalid character literal", "expected one printable ASCII character");
            return token(Kind::CharacterLiteral);
        }
        if (!valid) return invalid("Invalid string literal", "invalid bootstrap string literal");
        if (!closed) return invalid("Invalid string literal", "unterminated string");
        return token(Kind::StringLiteral);
    }
    if (rx_digit(first)) {
        while (rx_digit(at(end))) ++end;
        auto kind = Kind::IntegerLiteral;
        if (at(end) == '.' && rx_digit(at(end + 1))) {
            kind = Kind::FloatingPointLiteral;
            ++end;
            while (rx_digit(at(end))) ++end;
        }
        if (rx_letter(at(end)) || at(end) == '_') {
            while (rx_ident(at(end))) ++end;
            return invalid("Invalid numeric literal", "invalid numeric literal");
        }
        return token(kind);
    }
    if (rx_ident(first)) {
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
        case '.': return token(Kind::Dot);
        case '@': return token(Kind::AttributeMarker);
        case '=': case '!':
            if (at(end) == '=') ++end;
            return token(Kind::Operator);
        case '+': case '-': case '*': case '/': case '%': case '^': case '&': case '|':
        case '<': case '>': case '?': case '~':
            return token(Kind::Operator);
        default: return invalid("Invalid token", "unknown source character");
    }
}
}
#endif
