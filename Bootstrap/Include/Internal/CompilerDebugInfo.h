#ifndef ROBIX_COMPILER_DEBUG_INFO_H
#define ROBIX_COMPILER_DEBUG_INFO_H

#include "Diagnostic.h"
#include "RobixInternalAbi.h"
#include <map>
#include <sstream>
#include <utility>

namespace robix {
class CompilerDebugInfo {
    std::map<std::string, unsigned> files;
    unsigned next = 7;
    std::string nodes;

    static std::string quote(const std::string& text) {
        static constexpr char digits[] = "0123456789ABCDEF";
        std::string quoted = "\"";
        for (unsigned char c : text) {
            if (c == '"' || c == '\\' || c < 32 || c >= 127) {
                quoted += '\\';
                quoted += digits[c >> 4];
                quoted += digits[c & 15];
            } else quoted += static_cast<char>(c);
        }
        return quoted + '"';
    }

public:
    bool enabled = false;

    std::string function(const std::string& name, const std::string& symbol, const SourceSpan& location, std::string& body) {
        if (!enabled || !location.line || location.file.empty()) return {};
        const auto file = files.emplace(location.file, next);
        if (file.second) {
            ++next;
            nodes += "!" + std::to_string(file.first->second) +
                     " = !DIFile(filename: " + quote(location.file) + ", directory: \"\")\n";
        }
        const auto reference = "!" + std::to_string(next++);
        const auto fileRef = "!" + std::to_string(file.first->second);
        const auto line = std::to_string(location.line);
        nodes += reference + " = distinct !DISubprogram(name: " + quote(name) +
                 ", linkageName: " + quote(symbol) + ", scope: " + fileRef + ", file: " + fileRef +
                 ", line: " + line + ", type: !2, scopeLine: " + line +
                 ", spFlags: DISPFlagDefinition, unit: !0)\n";
        const auto position = "!" + std::to_string(next++);
        nodes += position + " = !DILocation(line: " + line + ", column: " +
                 std::to_string(location.column) + ", scope: " + reference + ")\n";
        std::istringstream instructions(body);
        std::string annotated;
        for (std::string instruction; std::getline(instructions, instruction);) {
            annotated += instruction;
            if (instruction.rfind("  ret ", 0) == 0 || instruction.rfind("  call ", 0) == 0 ||
                (instruction.rfind("  %", 0) == 0 && instruction.find(" = call ") != std::string::npos))
                annotated += ", !dbg " + position;
            annotated += '\n';
        }
        body = std::move(annotated);
        return " !dbg " + reference;
    }

    std::string metadata(const std::string& source, bool freestanding) const {
        const auto abi = "!5 = !{i32 1, !\"" ROBIX_INTERNAL_ABI_FLAG "\", i32 " +
                         std::to_string(ROBIX_INTERNAL_ABI_VERSION) + "}\n";
        const std::string flags = freestanding ? "!5, !6" : "!5";
        const std::string runtime = freestanding ? "!6 = !{i32 1, !\"" ROBIX_FREESTANDING_FLAG "\", i32 1}\n" : "";
        if (nodes.empty()) return "\n!llvm.module.flags = !{" + flags + "}\n" + abi + runtime;
        return "\n!llvm.dbg.cu = !{!0}\n!llvm.module.flags = !{!3, !4, " + flags + "}\n"
               "!0 = distinct !DICompileUnit(language: DW_LANG_C, file: !1, producer: \"Robix\", "
               "isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug)\n"
               "!1 = !DIFile(filename: " + quote(source) + ", directory: \"\")\n"
               "!2 = !DISubroutineType(types: !{})\n"
               "!3 = !{i32 2, !\"Debug Info Version\", i32 3}\n"
               "!4 = !{i32 2, !\"Dwarf Version\", i32 4}\n" + abi + runtime + nodes;
    }
};
}

#endif
