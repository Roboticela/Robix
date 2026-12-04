#ifndef ROBIX_LANGUAGE_SYNTAX_H
#define ROBIX_LANGUAGE_SYNTAX_H

#include <string_view>

namespace robix {

enum class SyntaxStatus { Extension, Legacy, Staged, GrammarPart };

struct LanguageSyntax {
    std::string_view spelling;
    std::string_view domain;
    SyntaxStatus status;
};

inline constexpr std::string_view languagePackage = "Robix.Language";
inline constexpr std::string_view languageSyntaxVersion = "1.0.0";
inline constexpr std::string_view languageSyntaxCompatibility = "^1.0.0";
inline constexpr LanguageSyntax languageSyntax[] = {
    {"For", "ControlFlow", SyntaxStatus::Extension},
    {"In", "ControlFlow", SyntaxStatus::GrammarPart},
    {"Repeat", "ControlFlow", SyntaxStatus::Extension},
    {"Loop", "ControlFlow", SyntaxStatus::Extension},
    {"Do", "ControlFlow", SyntaxStatus::Extension},
    {"When", "ControlFlow", SyntaxStatus::Extension},
    {"RepeatWhile", "ControlFlow", SyntaxStatus::Extension},
    {"Match", "Patterns", SyntaxStatus::Legacy},
    {"Case", "Patterns", SyntaxStatus::GrammarPart},
    {"Default", "Patterns", SyntaxStatus::GrammarPart},
    {"Enum", "DataTypes", SyntaxStatus::Legacy},
    {"Record", "DataTypes", SyntaxStatus::Legacy},
    {"Union", "DataTypes", SyntaxStatus::Legacy},
    {"CollectionLiteral", "Collections", SyntaxStatus::Legacy},
    {"Comprehension", "Collections", SyntaxStatus::Legacy},
    {"Try", "Exceptions", SyntaxStatus::Legacy},
    {"Catch", "Exceptions", SyntaxStatus::Legacy},
    {"Finally", "Exceptions", SyntaxStatus::GrammarPart},
    {"Throw", "Exceptions", SyntaxStatus::Legacy},
    {"Rethrow", "Exceptions", SyntaxStatus::Legacy},
    {"Using", "Resources", SyntaxStatus::Legacy},
    {"Defer", "Resources", SyntaxStatus::Legacy},
    {"Async", "Async", SyntaxStatus::Legacy},
    {"Await", "Async", SyntaxStatus::Legacy},
    {"CancelTask", "Async", SyntaxStatus::Legacy},
    {"TaskScope", "Async", SyntaxStatus::Legacy},
    {"Mutex", "Async", SyntaxStatus::Legacy},
    {"Lock", "Async", SyntaxStatus::Legacy},
    {"Channel", "Async", SyntaxStatus::Legacy},
    {"ChannelSend", "Async", SyntaxStatus::Legacy},
    {"ChannelReceive", "Async", SyntaxStatus::Legacy},
    {"DetachTask", "Async", SyntaxStatus::Legacy},
    {"Iterator", "Iteration", SyntaxStatus::Legacy},
    {"Yield", "Iteration", SyntaxStatus::GrammarPart},
    {"Requires", "Contracts", SyntaxStatus::Legacy},
    {"Ensures", "Contracts", SyntaxStatus::Legacy},
    {"Invariant", "Contracts", SyntaxStatus::Legacy},
    {"Extension", "Extensions", SyntaxStatus::Legacy},
    {"Explain", "Documentation", SyntaxStatus::Staged},
    {"Test", "Testing", SyntaxStatus::Legacy},
    {"Input", "Testing", SyntaxStatus::GrammarPart},
    {"Processing", "Testing", SyntaxStatus::GrammarPart},
    {"Setup", "Testing", SyntaxStatus::GrammarPart},
    {"Teardown", "Testing", SyntaxStatus::GrammarPart},
    {"Expect", "Testing", SyntaxStatus::Legacy},
    {"CompileTime", "Metaprogramming", SyntaxStatus::Legacy},
    {"Quote", "Metaprogramming", SyntaxStatus::Legacy},
    {"Splice", "Metaprogramming", SyntaxStatus::Legacy},
    {"Capture", "Metaprogramming", SyntaxStatus::Legacy},
    {"Asm", "Assembly", SyntaxStatus::Legacy},
    {"Extern", "Interop", SyntaxStatus::Legacy},
    {"ForeignContract", "Interop", SyntaxStatus::Legacy},
    {"TransferToNative", "Interop", SyntaxStatus::Legacy},
    {"AssemblyContract", "Interop", SyntaxStatus::Legacy},
    {"DmaContract", "Interop", SyntaxStatus::Legacy},
    {"Interrupt", "Interop", SyntaxStatus::Legacy},
    {"Section", "Interop", SyntaxStatus::Legacy},
};

inline const LanguageSyntax* syntaxRegistration(std::string_view spelling) {
    for (const auto& entry : languageSyntax)
        if (entry.spelling == spelling) return &entry;
    return nullptr;
}

inline std::string_view syntaxDomain(std::string_view path) {
    if (path.size() <= languagePackage.size() || path.substr(0, languagePackage.size()) != languagePackage ||
        path[languagePackage.size()] != '.') return {};
    const auto domain = path.substr(languagePackage.size() + 1);
    for (const auto& entry : languageSyntax)
        if (entry.domain == domain) return domain;
    return {};
}

}
#endif
