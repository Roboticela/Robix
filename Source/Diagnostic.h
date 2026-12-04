#ifndef ROBIX_DIAGNOSTIC_H
#define ROBIX_DIAGNOSTIC_H

#include "Secret.h"
#include "DiagnosticRules.h"
#include "SourceEncoding.h"
#include "Lexer.h"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace robix {

enum class Severity { Fatal, Error, Warning, Note, Suggestion, Information };

inline const char* severityName(Severity kind, bool json = false) {
    switch (kind) {
        case Severity::Fatal: return json ? "Fatal" : "fatal";
        case Severity::Error: return json ? "Error" : "error";
        case Severity::Warning: return json ? "Warning" : "warning";
        case Severity::Note: return json ? "Note" : "note";
        case Severity::Suggestion: return json ? "Suggestion" : "suggestion";
        case Severity::Information: return json ? "Information" : "information";
    }
    return "error";
}

inline std::string jsonString(const std::string& value) {
    std::string result = "\"";
    const char* hex = "0123456789abcdef";
    for (unsigned char ch : value) {
        if (ch == '"' || ch == '\\') { result += '\\'; result += static_cast<char>(ch); }
        else if (ch < 32) {
            result += "\\u00";
            result += hex[ch >> 4];
            result += hex[ch & 15];
        } else result += static_cast<char>(ch);
    }
    return result + "\"";
}

inline std::string displayPath(const std::string& path) {
    if (path.empty()) return {};
    const auto file = std::filesystem::path(path).lexically_normal();
    if (!file.is_absolute())
        return file.begin() != file.end() && *file.begin() == ".." ? file.filename().generic_string() : file.generic_string();
    std::error_code error;
    const auto current = std::filesystem::current_path(error);
    const auto relative = error ? std::filesystem::path{} : file.lexically_relative(current);
    if (relative.empty() || *relative.begin() == "..") return file.filename().generic_string();
    return relative.generic_string();
}

inline std::string diagnosticText(std::string text) {
    text = redact(text);
    bool quoted = false;
    for (auto& ch : text) {
        if (ch == '"') { quoted = !quoted; continue; }
        if (quoted) ch = '*';
        else if (static_cast<unsigned char>(ch) < 32 || ch == 127) ch = ' ';
    }
    if (text.size() > 1000) text = text.substr(0, 1000) + "...";
    return text;
}

struct SourceSpan {
    std::string file;
    size_t line = 0, column = 0, endLine = 0, endColumn = 0;
    std::string excerpt;
    size_t excerptColumn = 1;
    size_t byteStart = 0, byteEnd = 0, displayColumn = 0, endDisplayColumn = 0;

    std::string label() const {
        auto loc = displayPath(file);
        if (line) loc += ":" + std::to_string(line) + ":" + std::to_string(column);
        return loc;
    }

    static SourceSpan at(const std::string& file, const std::string& source,
                         size_t first, size_t last, size_t omittedLines = 0, size_t omittedColumns = 0) {
        first = std::min(first, source.size());
        last = std::max(first, std::min(last, source.size()));
        const auto lines = static_cast<size_t>(std::count(source.begin(), source.begin() + first, '\n'));
        const auto endLines = static_cast<size_t>(std::count(source.begin(), source.begin() + last, '\n'));
        auto startOf = [&](size_t offset) {
            const auto newline = offset ? source.rfind('\n', offset - 1) : std::string::npos;
            return newline == std::string::npos ? std::min(offset, rx_bom(source.data(), source.size())) : newline + 1;
        };
        auto render = [](uint32_t scalar, bool valid, size_t display) {
            if (scalar == '\t') return std::string(4 - display % 4, ' ');
            if (scalar == '\r' || scalar == '\n') return std::string{};
            if (scalar >= 32 && scalar < 127) return std::string(1, static_cast<char>(scalar));
            std::ostringstream escaped;
            escaped << (valid ? "\\u{" : "\\x{") << std::uppercase << std::hex << scalar << '}';
            return escaped.str();
        };
        auto measure = [&](size_t begin, size_t end, size_t prefix) {
            auto logical = prefix, display = prefix;
            while (begin < end) {
                uint32_t scalar = static_cast<unsigned char>(source[begin]);
                const auto width = rx_scalar(source.data() + begin, source.size() - begin, &scalar);
                if (scalar != '\r') ++logical;
                display += render(scalar, width != 0, display).size();
                begin += width ? width : 1;
            }
            return std::pair{logical + 1, display + 1};
        };
        const auto start = startOf(first);
        const auto prefix = lines == 0 ? omittedColumns : 0;
        const auto [column, displayColumn] = measure(start, first, prefix);
        const auto [endColumn, endDisplay] = measure(startOf(last), last, endLines == 0 ? omittedColumns : 0);
        const auto finish = source.find('\n', start);
        const auto endExcerpt = finish == std::string::npos ? source.size() : finish;
        const auto minimum = displayColumn > 45 ? displayColumn - 45 : 1;
        std::string excerpt;
        auto current = lex(source, rx_bom(source.data(), source.size()));
        auto display = prefix;
        size_t excerptStart = prefix + 1;
        for (auto i = start; i < endExcerpt && display < displayColumn + 75;) {
            uint32_t ch = static_cast<unsigned char>(source[i]);
            const auto width = rx_scalar(source.data() + i, source.size() - i, &ch);
            auto shown = render(ch, width != 0, display);
            while (current.end <= i && current.kind != TokenKind::EndOfFile) current = lex(source, current.end);
            const bool literal = current.kind == TokenKind::StringLiteral || current.kind == TokenKind::CharacterLiteral ||
                current.kind == TokenKind::InterpolatedStringLiteral || (current.kind == TokenKind::Invalid &&
                    (source[current.start] == '"' || source[current.start] == '\'' ||
                     source.compare(current.start, 2, "$\"") == 0 || source.compare(current.start, 2, "r\"") == 0));
            if (literal && !((ch == '"' || ch == '\'') && (i == current.start || i + 1 == current.end)))
                shown.assign(shown.size(), '*');
            if (display + 1 >= minimum) excerpt += shown;
            else excerptStart = display + shown.size() + 1;
            display += shown.size();
            i += width ? width : 1;
        }
        return {file, omittedLines + lines + 1, column, omittedLines + endLines + 1, endColumn,
                excerpt, excerptStart, first, last, displayColumn, endDisplay};
    }
};

struct RelatedLocation {
    std::string message;
    SourceSpan span;
};

struct Diagnostic {
    Severity severity;
    std::string location;
    std::string code;
    std::string message;
    std::string title, expected, actual, suggestion;
    SourceSpan span{};
    std::vector<RelatedLocation> related{};

    std::string summary() const {
        const auto where = span.line ? span.label() : displayPath(location);
        return (where.empty() ? "" : redact(where) + ": ") + severityName(severity) +
               (code.empty() ? "" : " [" + code + "]") +
               (title.empty() ? "" : " " + title + ":") + " " + diagnosticText(message);
    }

    static void jsonSpan(std::ostream& output, const SourceSpan& site) {
        output << "{\"File\":" << jsonString(redact(displayPath(site.file))) << ",\"Line\":" << site.line
               << ",\"Column\":" << site.column << ",\"EndLine\":" << site.endLine
               << ",\"EndColumn\":" << site.endColumn;
        if (site.displayColumn)
            output << ",\"ByteStart\":" << site.byteStart << ",\"ByteEnd\":" << site.byteEnd
                   << ",\"DisplayColumn\":" << site.displayColumn << ",\"EndDisplayColumn\":" << site.endDisplayColumn;
        output << '}';
    }

    void print(std::ostream& stream, bool json = false, bool color = false) const {
        const auto* rule = diagnosticRule(code);
        auto style = [&](const std::string& text, const char* code) {
            return color ? "\x1b[" + std::string(code) + "m" + text + "\x1b[0m" : text;
        };
        if (json) {
            stream << "{\"Event\":\"Diagnostic\",\"Severity\":\"" << severityName(severity, true)
                   << "\",\"Code\":" << jsonString(code) << ",\"Title\":" << jsonString(redact(title))
                   << ",\"Message\":" << jsonString(diagnosticText(message))
                   << ",\"Expected\":" << jsonString(redact(expected)) << ",\"Actual\":" << jsonString(redact(actual))
                   << ",\"Suggestion\":" << jsonString(redact(suggestion)) << ",\"Location\":";
            jsonSpan(stream, span.file.empty() ? SourceSpan{location} : span);
            stream << ",\"Related\":[";
            bool comma = false;
            for (const auto& item : related) {
                if (comma) stream << ',';
                comma = true;
                stream << "{\"Message\":" << jsonString(redact(item.message)) << ",\"Location\":";
                jsonSpan(stream, item.span);
                stream << '}';
            }
            stream << ']';
            if (rule)
                stream << ",\"Specification\":{\"Section\":" << jsonString(std::string(rule->section))
                       << ",\"Document\":" << jsonString("Documentation/Specification/" + std::string(rule->document)) << '}'
                       << ",\"CodeStatus\":" << jsonString(std::string(diagnosticRegistryStatus));
            stream << "}\n";
            return;
        }
        const char* colorCode = severity == Severity::Fatal || severity == Severity::Error ? "91" :
                                severity == Severity::Warning ? "93" : "96";
        stream << style(summary(), colorCode) << '\n';
        if (!span.excerpt.empty()) {
            const auto column = span.displayColumn ? span.displayColumn : span.column;
            const auto endColumn = span.endDisplayColumn ? span.endDisplayColumn : span.endColumn;
            const auto offset = column < span.excerptColumn ? 0 :
                                std::min(column - span.excerptColumn, span.excerpt.size());
            const auto width = span.endLine == span.line && endColumn > column ?
                               std::min(endColumn - column, span.excerpt.size() - offset) : 1;
            const auto clean = redact(span.excerpt);
            stream << "  " << (clean == span.excerpt ? style(clean.substr(0, offset), "90") +
                   style(clean.substr(offset, width), "96") +
                   style(clean.substr(offset + std::min(width, clean.size() - offset)), "90") : clean) << '\n'
                   << "  " << std::string(offset, ' ') << style(std::string(std::max<size_t>(1, width), '^'), colorCode) << '\n';
        }
        for (const auto& item : related)
            stream << style(redact(item.span.label() + ": note " + item.message), "96") << '\n';
        if (!suggestion.empty()) stream << style("suggestion: " + redact(suggestion), "92") << '\n';
        if (rule)
            stream << style("specification: " + std::string(rule->section) + " Documentation/Specification/" +
                            std::string(rule->document), "96") << '\n';
    }

    void record(std::ostream& stream) const {
        auto q = [](const std::string& text) {
            std::ostringstream quoted;
            quoted << std::quoted(redact(text));
            return quoted.str();
        };
        auto writeSpan = [&](const SourceSpan& site) {
            stream << ' ' << std::quoted(diagnosticText(site.file)) << ' ' << site.line << ' ' << site.column
                   << ' ' << site.endLine << ' ' << site.endColumn << ' ' << site.excerptColumn << ' '
                   << q(site.excerpt) << ' ' << site.byteStart << ' ' << site.byteEnd << ' '
                   << site.displayColumn << ' ' << site.endDisplayColumn;
        };
        stream << "RobixDiagnostic " << static_cast<int>(severity) << ' ' << std::quoted(diagnosticText(location))
               << ' ' << q(code) << ' ' << q(title) << ' ' << std::quoted(diagnosticText(message))
               << ' ' << q(expected) << ' ' << q(actual) << ' ' << q(suggestion);
        writeSpan(span);
        stream << ' ' << related.size();
        for (const auto& item : related) {
            stream << ' ' << q(item.message);
            writeSpan(item.span);
        }
        stream << '\n';
    }

    static bool fromRecord(const std::string& line, Diagnostic& result) {
        if (line.rfind("RobixDiagnostic ", 0) != 0) return false;
        std::istringstream stream(line.substr(16));
        int level = -1;
        stream >> level >> std::quoted(result.location) >> std::quoted(result.code) >> std::quoted(result.title)
               >> std::quoted(result.message) >> std::quoted(result.expected) >> std::quoted(result.actual)
               >> std::quoted(result.suggestion);
        if (!stream || level < 0 || level > static_cast<int>(Severity::Information)) return false;
        result.severity = static_cast<Severity>(level);
        auto readSpan = [&](SourceSpan& site) {
            stream >> std::quoted(site.file) >> site.line >> site.column >> site.endLine >> site.endColumn
                   >> site.excerptColumn >> std::quoted(site.excerpt) >> site.byteStart >> site.byteEnd
                   >> site.displayColumn >> site.endDisplayColumn;
        };
        readSpan(result.span);
        size_t count = 0;
        stream >> count;
        if (!stream || count > 64) return false;
        for (size_t index = 0; index < count; ++index) {
            RelatedLocation item;
            stream >> std::quoted(item.message);
            readSpan(item.span);
            result.related.push_back(std::move(item));
        }
        return static_cast<bool>(stream);
    }
};

class DiagnosticFailure : public std::runtime_error {
public:
    Diagnostic detail;
    explicit DiagnosticFailure(Diagnostic issue) : std::runtime_error(issue.message), detail(std::move(issue)) {}
};

}
#endif
