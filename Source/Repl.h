#ifndef ROBIX_REPL_H
#define ROBIX_REPL_H

#include "Lexer.h"
#include <regex>
#include <set>
#include <memory>
#include <string_view>

static std::string platformName() {
#if defined(_WIN32)
    const char* system = "Windows";
#elif defined(__APPLE__)
    const char* system = "macOS";
#elif defined(__linux__)
    const char* system = "Linux";
#else
    const char* system = "Native";
#endif
#if defined(_M_X64) || defined(__x86_64__)
    return std::string(system) + " x86-64";
#elif defined(_M_ARM64) || defined(__aarch64__)
    return std::string(system) + " ARM64";
#else
    return system;
#endif
}

class InteractiveSession {
    enum class BindingKind { Immutable, Mutable, Dynamic };
    struct Scalar {
        std::string type, value;
        BindingKind kind = BindingKind::Immutable;
    };

    const fs::path base, workspace, source, module;
    Options options;
    robix::Terminal& terminal;
    std::string imports, declarations, pending;
    std::map<std::string, Scalar> variables;
    std::map<std::string, std::unique_ptr<int32_t>> cells;
    std::set<std::string> blockSyntax, expressionSyntax;

    static std::string trim(const std::string& text) {
        const auto first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return {};
        return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    }

    static bool starts(const std::string& text, const std::string& prefix) {
        return text.rfind(prefix, 0) == 0;
    }

    static bool declaration(const std::string& line) {
        for (const auto* keyword : {"Const ", "Import ", "Function ", "Class ", "Struct ", "Enum ", "Interface "})
            if (starts(line, keyword)) return true;
        return false;
    }

    static std::string withoutOuterTrivia(const std::string& text) {
        size_t begin = text.size(), end = 0;
        for (size_t offset = 0; offset < text.size();) {
            const auto item = robix::lex(text, offset);
            offset = item.end;
            if (item.trivia()) continue;
            if (begin == text.size()) begin = item.start;
            end = item.end;
        }
        return end > begin ? text.substr(begin, end - begin) : std::string{};
    }

    bool incomplete(std::string text) const {
        text = withoutOuterTrivia(text);
        for (const auto* prefix : {":Define ", ":Eval ", ":Inspect ", ":Type "}) {
            if (starts(text, prefix)) { text = trim(text.substr(std::string(prefix).size())); break; }
        }
        if (text.empty()) return false;
        using Kind = robix::TokenKind;
        std::vector<Kind> nesting;
        std::string firstWord, lastWord;
        bool foundBlock = false;
        for (size_t offset = 0; offset < text.size();) {
            const auto item = robix::lex(text, offset);
            offset = item.end;
            if (item.kind == Kind::Invalid)
                return item.message && std::string_view(item.message).rfind("unterminated", 0) == 0;
            if (!item.trivia()) {
                lastWord = text.substr(item.start, item.end - item.start);
                if (firstWord.empty()) firstWord = lastWord;
            }
            if (item.kind == Kind::OpenParenthesis) nesting.push_back(Kind::CloseParenthesis);
            if (item.kind == Kind::OpenBrace) {
                if (nesting.empty()) foundBlock = true;
                nesting.push_back(Kind::CloseBrace);
            }
            if (item.kind == Kind::OpenBracket) nesting.push_back(Kind::CloseBracket);
            if (item.kind == Kind::CloseParenthesis || item.kind == Kind::CloseBrace || item.kind == Kind::CloseBracket) {
                if (nesting.empty() || nesting.back() != item.kind) return false;
                nesting.pop_back();
            }
        }
        if (!nesting.empty()) return true;
        if (blockSyntax.count(firstWord) && (!foundBlock || lastWord == "Else" || lastWord == "While"))
            return true;
        if (expressionSyntax.count(firstWord) && firstWord == text) return true;
        if (text.find_last_not_of("+-*^&|=,:<") != text.size()-1) return true;
        if (starts(text, "Const ") || starts(text, "Import ") || starts(text, "Var ") ||
            starts(text, "Mut Var ") || starts(text, "Let ")) return text.back() != ';';
        if (declaration(text)) return text.find('{') == std::string::npos;
        return false;
    }

    void updateSyntax() {
        blockSyntax.clear();
        expressionSyntax.clear();
        std::istringstream lowered(read(module));
        for (std::string line; std::getline(lowered, line);) {
            constexpr std::string_view block = "; robix.interactive.block ";
            constexpr std::string_view expression = "; robix.interactive.expression ";
            if (starts(line, std::string(block))) blockSyntax.insert(trim(line.substr(block.size())));
            if (starts(line, std::string(expression))) expressionSyntax.insert(trim(line.substr(expression.size())));
        }
    }

    std::vector<std::string> completions() const {
        std::vector<std::string> names{":Define", ":Eval", ":Inspect", ":Type", ":Memory", ":Cancel",
            ":Reset", ":Drop", ":Quit", ":Help", "Var", "Mut", "Let", "IsType", "AsType", "Const", "Function", "Return", "Import", "Class", "Struct",
            "Interface", "Enum", "True", "False", "If", "While", "Int32", "Bool", "Ptr"};
        static const std::regex declared(R"(\b(?:Const|Import|Function|Class|Struct|Interface|Enum)\s+([A-Za-z_][A-Za-z_0-9]*))");
        const auto definitions = imports + declarations;
        for (std::sregex_iterator it(definitions.begin(), definitions.end(), declared), end; it != end; ++it)
            names.push_back((*it)[1].str());
        for (const auto& [name, variable] : variables) names.push_back(name);
        for (const auto& [name, cell] : cells) names.push_back(name);
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        return names;
    }

    void error(const std::string& detail) const {
        terminal.diagnostic({robix::Severity::Error, "Robix", "Session001", detail, "Interactive input rejected"});
    }

    std::string prelude() const {
        std::string result;
        for (const auto& [name, variable] : variables) {
            const auto declaration = variable.kind == BindingKind::Dynamic ? "Let " + name : "Var " + name + ": " + variable.type;
            result += declaration + " = " + variable.value + ";\n";
        }
        for (const auto& [name, cell] : cells)
            result += "Using Var " + name + " = Own(" + std::to_string(*cell) + ");\n";
        return result;
    }

    Scalar evaluate(const std::string& expression, bool executeValue) {
        if (expression.empty()) throw std::runtime_error("expected an expression");
        std::string inspectedBinding = "sessionInspection";
        while (variables.count(inspectedBinding) || expression.find(inspectedBinding) != std::string::npos)
            inspectedBinding += "Value";
        const auto common = imports + declarations +
            "\nExtern Function SessionPrint(value: Int32): Void;\n"
            "ForeignContract SessionPrint = CallerSynchronized;\nFunction Main(): Int32 {\n" +
            prelude() + "Var " + inspectedBinding + " = (" + expression + ");\n";
        write(source, common + "Return 0;\n}\n");
        std::string inspection;
        if (generate(base, source, module, options, false, &terminal, &inspection, inspectedBinding)) return {};
        Scalar result{inspection, {}};
        if (result.type.empty()) throw std::runtime_error("compiler did not report the expression type");
        if (executeValue && result.type == "Void") {
            const auto status = interpret(base, workspace, module, options.debug, terminal, workspace / "Result.txt");
            if (status) throw std::runtime_error("evaluation exited with status " + std::to_string(status));
            return result;
        }
        if (!executeValue || (result.type != "Int32" && result.type != "Bool")) return result;
        if (result.type == "Bool")
            write(source, common + "If (" + inspectedBinding + ") { Unsafe(SessionPrint(1)); Return 0; }\nUnsafe(SessionPrint(0)); Return 0;\n}\n");
        else write(source, common + "Unsafe(SessionPrint(" + inspectedBinding + ")); Return 0;\n}\n");
        if (generate(base, source, module, options, false, &terminal)) return {};
        const auto output = workspace / "Result.txt";
        const auto status = interpret(base, workspace, module, options.debug, terminal, output);
        if (status) throw std::runtime_error("evaluation exited with status " + std::to_string(status));
        const auto printed = trim(read(output));
        const size_t firstDigit = !printed.empty() && printed.front() == '-' ? 1 : 0;
        if (printed.size() <= firstDigit || printed.find_first_not_of("0123456789", firstDigit) != std::string::npos)
            throw std::runtime_error("evaluation did not return a scalar value");
        if (result.type == "Bool" && printed != "0" && printed != "1")
            throw std::runtime_error("evaluation returned an invalid scalar value");
        result.value = result.type == "Bool" ? (printed == "1" ? "True" : "False") : printed;
        return result;
    }

    void submit(std::string line) {
        line = withoutOuterTrivia(line);
        if (line.empty()) return;
        if (starts(line, ":Define ")) line = trim(line.substr(8));
        if (declaration(line)) {
            const bool importing = starts(line, "Import ");
            const auto proposed = (importing ? imports : declarations) + line + '\n';
            write(source, importing ? proposed + declarations : imports + proposed);
            if (!generate(base, source, module, options, true, &terminal)) {
                (importing ? imports : declarations) = proposed;
                updateSyntax();
                if (terminal.json()) terminal.event("Defined", line);
            }
            return;
        }
        if (line == ":Memory") {
            auto reports = options;
            reports.report = true;
            write(source, imports + declarations + "Function Main(): Int32 {\n" + prelude() + "Return 0;\n}\n");
            if (!generate(base, source, module, reports, false, &terminal))
                terminal.event("Memory", std::to_string(variables.size()) + " scalar bindings retained by the session" +
                    (cells.empty() ? "" : ", " + std::to_string(cells.size()) + " owned cells"));
            return;
        }
        if (starts(line, ":Drop ")) {
            const auto name = trim(line.substr(6));
            if (!cells.erase(name)) throw std::runtime_error("expected an existing session-owned cell");
            terminal.event("Released", name);
            return;
        }
        const auto first = robix::lex(line, 0);
        if (blockSyntax.count(line.substr(0, first.end))) {
            write(source, imports + declarations + "Function Main(): Int32 {\n" + prelude() + line + "\nReturn 0;\n}\n");
            if (!generate(base, source, module, options, false, &terminal) &&
                interpret(base, workspace, module, options.debug, terminal))
                throw std::runtime_error("interactive statement failed");
            return;
        }
        std::smatch binding;
        static const std::regex owned(R"(^Var\s+([a-z][A-Za-z_0-9]*)\s*=\s*Own\s*\(([\s\S]+)\)\s*;$)");
        if (std::regex_match(line, binding, owned)) {
            const auto name = binding[1].str();
            if (cells.count(name) || variables.count(name))
                throw std::runtime_error("duplicate session binding '" + name + "'");
            if (options.allocator == "None" || options.allocator == "External")
                throw std::runtime_error("session ownership requires the system allocator");
            const auto value = evaluate(binding[2], true);
            if (value.type.empty()) return;
            if (value.type != "Int32" || value.value.empty())
                throw std::runtime_error("a session-owned cell requires Int32");
            cells.emplace(name, std::make_unique<int32_t>(std::stol(value.value)));
            terminal.event("Bound", name + " = Own(" + value.value + ")");
            return;
        }
        static const std::regex writeCell(R"(^WriteCell\s*\(\s*([a-z][A-Za-z_0-9]*)\s*,\s*([\s\S]+)\)\s*;?$)");
        if (std::regex_match(line, binding, writeCell)) {
            const auto cell = cells.find(binding[1].str());
            if (cell == cells.end()) throw std::runtime_error("expected an existing session-owned cell");
            const auto value = evaluate(binding[2], true);
            if (value.type.empty()) return;
            if (value.type != "Int32" || value.value.empty())
                throw std::runtime_error("a session-owned cell requires Int32");
            *cell->second = static_cast<int32_t>(std::stol(value.value));
            return;
        }
        static const std::regex entry(R"(^(?:(Mut\s+)?Var\s+|(Let)\s+)([a-z][A-Za-z_0-9]*)(?:\s*:\s*(Int32|Bool))?\s*=\s*([\s\S]+);$)");
        if (std::regex_match(line, binding, entry)) {
            const auto name = binding[3].str();
            if (cells.count(name) || variables.count(name)) throw std::runtime_error("duplicate session binding '" + name + "'");
            if (binding[2].matched && binding[4].matched)
                throw std::runtime_error("Let bindings do not take a static type annotation");
            auto value = evaluate(binding[5], true);
            if (value.type.empty()) return;
            if (value.value.empty() || (binding[4].matched && value.type != binding[4]))
                throw std::runtime_error("session bindings require a matching Int32 or Bool value");
            if (binding[2].matched) value.kind = BindingKind::Dynamic;
            else if (binding[1].matched) value.kind = BindingKind::Mutable;
            variables.emplace(name, value);
            terminal.event("Bound", name + " = " + value.value);
            return;
        }
        static const std::regex assignment(R"(^([a-z][A-Za-z_0-9]*)\s*=(?!=)\s*([\s\S]+)$)");
        if (std::regex_match(line, binding, assignment)) {
            auto variable = variables.find(binding[1]);
            if (variable == variables.end() || variable->second.kind == BindingKind::Immutable)
                throw std::runtime_error("assignment requires an existing Mut Var or Let session binding");
            auto expression = trim(binding[2]);
            if (!expression.empty() && expression.back() == ';') expression.pop_back();
            const auto value = evaluate(expression, true);
            if (value.type.empty()) return;
            if (value.value.empty()) throw std::runtime_error("session bindings retain Int32 or Bool values");
            if (variable->second.kind == BindingKind::Dynamic) variable->second.type = value.type;
            else if (value.type != variable->second.type)
                throw std::runtime_error("assignment must preserve the session binding type");
            variable->second.value = value.value;
            terminal.event("Assigned", binding[1].str() + " = " + value.value);
            return;
        }
        const bool inspect = starts(line, ":Inspect ");
        const bool typeOnly = starts(line, ":Type ");
        if (inspect) line = trim(line.substr(9));
        else if (typeOnly) line = trim(line.substr(6));
        else if (starts(line, ":Eval ")) line = trim(line.substr(6));
        else if (!line.empty() && line.front() == ':') throw std::runtime_error("unknown session command");
        if (!line.empty() && line.back() == ';') line.pop_back();
        const auto value = evaluate(line, !typeOnly);
        if (value.type.empty()) return;
        if (value.type == "Void" && !typeOnly && !inspect) return;
        if (inspect) {
            const auto size = value.type == "Int32" ? " (4-byte scalar)" :
                              value.type == "Bool" ? " (1-bit value)" : "";
            terminal.event("Inspection", value.type + std::string(size) +
                                          (value.value.empty() ? "" : " = " + value.value));
        } else terminal.event(typeOnly ? "Type" : "Result",
                              value.value.empty() ? value.type : value.value);
    }

    void clearSession() {
        cells.clear();
        variables.clear();
        blockSyntax.clear();
        expressionSyntax.clear();
        pending.clear();
        imports.clear();
        declarations.clear();
    }

public:
    InteractiveSession(const fs::path& baseDirectory, const fs::path& workDirectory,
                       const Options& settings, robix::Terminal& ui)
        : base(baseDirectory), workspace(workDirectory), source(workspace / "Session.rx"),
          module(workspace / "Session.ll"), options(settings), terminal(ui) {}

    ~InteractiveSession() { clearSession(); }

    int run() {
        if (terminal.interactive()) terminal.banner("Robix", platformName());
        std::string line;
        for (;;) {
            const auto state = terminal.line(!pending.empty(), completions(), line);
            if (state == robix::Terminal::Input::End) break;
            const auto text = trim(line);
            if (state == robix::Terminal::Input::Cancel || text == ":Cancel") {
                pending.clear();
                terminal.event("Cancelled", "Input cancelled");
                continue;
            }
            if (text == ":Quit") return 0;
            if (text == ":Reset") {
                clearSession();
                terminal.event("Reset", "Session reset");
                continue;
            }
            if (text == ":Help" && pending.empty()) {
                terminal.event("Help", ":Define, :Eval, :Inspect, :Type, :Memory, :Drop, :Cancel, :Reset, :Quit");
                continue;
            }
            if (text.empty() && pending.empty()) continue;
            pending += (pending.empty() ? "" : "\n") + line;
            if (incomplete(pending)) continue;
            const auto complete = trim(pending);
            pending.clear();
            try { submit(complete); }
            catch (const std::exception& failure) { error(failure.what()); }
        }
        if (!pending.empty()) {
            error("incomplete interactive input");
            return 1;
        }
        return 0;
    }
};

#endif
