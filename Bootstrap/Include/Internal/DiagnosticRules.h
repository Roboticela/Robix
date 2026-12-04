#ifndef ROBIX_DIAGNOSTIC_RULES_H
#define ROBIX_DIAGNOSTIC_RULES_H

#include <string_view>

namespace robix {

inline constexpr int diagnosticRegistryReconciliationPhase = 5;
inline constexpr std::string_view diagnosticRegistryStatus = "Provisional";

struct DiagnosticRule {
    std::string_view family;
    std::string_view section;
    std::string_view document;
};

inline constexpr DiagnosticRule diagnosticRules[] = {
    {"03.", "2.04", "NamingRules.md"},
    {"Assembly", "2.43", "NativeAccess.md"},
    {"Async", "2.40", "ControlFlow.md"},
    {"Atomic", "2.40", "ControlFlow.md"},
    {"Attribute", "2.41", "SyntaxRegistry.md"},
    {"Binding", "2.13", "Bindings.md"},
    {"Borrow", "2.32", "Ownership.md"},
    {"Call", "2.22", "Functions.md"},
    {"Callable", "2.23", "Callables.md"},
    {"Channel", "2.40", "ControlFlow.md"},
    {"Class", "2.24", "Classes.md"},
    {"Cleanup", "2.39", "Ownership.md"},
    {"Collection", "2.37", "Expressions.md"},
    {"Contract", "2.41", "ControlFlow.md"},
    {"Conversion", "2.19", "Types.md"},
    {"Encoding", "2.02", "SourceEncoding.md"},
    {"Enum", "2.36", "Enumerations.md"},
    {"Exception", "2.38", "Errors.md"},
    {"Exit", "2.44", "ExecutionUnits.md"},
    {"Expression", "2.15", "Expressions.md"},
    {"Flow", "2.21", "ControlFlow.md"},
    {"Generic", "2.29", "Generics.md"},
    {"Growth", "2.34", "MemoryGrowth.md"},
    {"Interface", "2.27", "Interfaces.md"},
    {"Iteration", "2.37", "Expressions.md"},
    {"Keyword", "2.05", "KernelKeywords.md"},
    {"Layout", "2.35", "NativeAccess.md"},
    {"Lexical", "2.03", "LexicalTokens.md"},
    {"Lifecycle", "2.25", "Lifecycle.md"},
    {"Lock", "2.40", "ControlFlow.md"},
    {"Match", "2.36", "Enumerations.md"},
    {"Modifier", "2.06", "Modifiers.md"},
    {"Name", "2.04", "NamingRules.md"},
    {"Native", "2.43", "NativeAccess.md"},
    {"Null", "2.30", "Nullability.md"},
    {"Numeric", "2.09", "NumericLiterals.md"},
    {"Ownership", "2.31", "Ownership.md"},
    {"Package", "2.11", "PackageImports.md"},
    {"Panic", "2.38", "Errors.md"},
    {"Pattern", "2.42", "SyntaxRegistry.md"},
    {"Pointer", "2.35", "NativeAccess.md"},
    {"Property", "2.28", "Properties.md"},
    {"Result", "2.38", "Errors.md"},
    {"Runtime", "2.48", "Verification.md"},
    {"Safety", "2.48", "Verification.md"},
    {"Session", "2.47", "Interactive.md"},
    {"Source", "2.49", "Verification.md"},
    {"String", "2.10", "StringLiterals.md"},
    {"Struct", "2.26", "Structs.md"},
    {"Syntax", "2.49", "Verification.md"},
    {"Test", "2.45", "ExecutionUnits.md"},
    {"Type", "2.14", "Types.md"},
    {"Union", "2.36", "Enumerations.md"},
    {"Unit", "2.12", "CompilationUnits.md"},
    {"Unsafe", "2.35", "NativeAccess.md"},
};

inline const DiagnosticRule* diagnosticRule(std::string_view code) {
    for (const auto& rule : diagnosticRules)
        if (code.substr(0, rule.family.size()) == rule.family) return &rule;
    return nullptr;
}

}
#endif
