#ifndef ROBIX_ASSEMBLY_EXTENSION_H
#define ROBIX_ASSEMBLY_EXTENSION_H

#include <sstream>
#include <set>
#include <cctype>
#include <stdexcept>
#include <string>
#include <vector>

struct AssemblyExtension {
    std::string constraints;
    std::vector<std::string> inputs;
    bool memory = false;

    static bool privilegedRegister(std::string name) {
        for (auto& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const auto bank = name.substr(0, 2);
        return name == "xcr0" || name == "msr" ||
               (name.size() > 2 && (bank == "cr" || bank == "dr" || bank == "tr") &&
                name.find_first_not_of("0123456789", 2) == std::string::npos);
    }

    static void verifyControlFlow(const std::string& source) {
#if !defined(_M_X64) && !defined(__x86_64__)
        throw std::runtime_error("inline assembly requires the checked x86-64 instruction subset");
#endif
        static const std::set<std::string> instructions{
            "nop", "mov", "movb", "movw", "movl", "movq", "movzbl", "movzwl",
            "lea", "leal", "leaq", "add", "addb", "addw", "addl", "addq",
            "sub", "subb", "subw", "subl", "subq", "imul", "imull", "imulq",
            "and", "andl", "andq", "or", "orl", "orq", "xor", "xorl", "xorq",
            "not", "notl", "notq", "neg", "negl", "negq", "cmp", "cmpl", "cmpq",
            "test", "testl", "testq", "shl", "shll", "shlq", "shr", "shrl", "shrq",
            "sar", "sarl", "sarq", "bswap", "bswapl", "bswapq"
        };
        std::string line;
        std::istringstream lines(source);
        while (std::getline(lines, line)) {
            std::string piece;
            std::istringstream pieces(line);
            while (std::getline(pieces, piece, ';')) {
                const auto first = piece.find_first_not_of(" \t\r");
                if (first == std::string::npos) continue;
                const auto end = piece.find_first_of(" \t\r", first);
                auto opcode = piece.substr(first, end - first);
                for (auto& ch : opcode) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (opcode == "hlt" || opcode == "cli" || opcode == "sti" || opcode == "invlpg" ||
                    opcode == "rdmsr" || opcode == "wrmsr")
                    throw std::runtime_error("privileged instructions are unavailable in inline assembly");
                if (!instructions.count(opcode) || piece.find_first_of(":{}\\\"#") != std::string::npos)
                    throw std::runtime_error("inline assembly must fall through; unavailable instruction or operand syntax '" + opcode + "'");
                if (end != std::string::npos) {
                    static const std::set<std::string> frameRegisters{"sp", "esp", "rsp", "spl", "bp", "ebp", "rbp", "bpl"};
                    for (size_t offset = end; offset < piece.size();) {
                        if (!std::isalnum(static_cast<unsigned char>(piece[offset])) && piece[offset] != '_') {
                            ++offset;
                            continue;
                        }
                        const auto start = offset++;
                        while (offset < piece.size() && (std::isalnum(static_cast<unsigned char>(piece[offset])) || piece[offset] == '_'))
                            ++offset;
                        auto operand = piece.substr(start, offset - start);
                        for (auto& ch : operand) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                        if (privilegedRegister(operand))
                            throw std::runtime_error("inline assembly cannot access privileged processor registers");
                        if (frameRegisters.count(operand))
                            throw std::runtime_error("inline assembly cannot access the compiler-managed stack or frame pointer");
                    }
                }
            }
        }
    }

    AssemblyExtension(const std::string& list, const std::string& effects, bool returnsValue)
        : constraints(list) {
        if (effects != "NoMemory" && effects != "ReadMemory" &&
            effects != "WriteMemory" && effects != "ReadWriteMemory")
            throw std::runtime_error("Asm requires an explicit memory-effect contract");
        memory = effects != "NoMemory";

        if (!list.empty() && list.back() == ',') throw std::runtime_error("empty assembly operand constraint");
        std::istringstream fields(list);
        std::string field;
        size_t outputs = 0;
        bool clobbers = false;
        bool memoryClobber = false;
        while (std::getline(fields, field, ',')) {
            if (field.empty()) throw std::runtime_error("empty assembly operand constraint");
            if (field.rfind("~{", 0) == 0 && field.size() > 3 && field.back() == '}') {
                const auto reg = field.substr(2, field.size() - 3);
                if (privilegedRegister(reg))
                    throw std::runtime_error("Asm cannot clobber privileged processor registers");
                if (reg == "sp" || reg == "esp" || reg == "rsp" || reg == "spl" ||
                    reg == "bp" || reg == "ebp" || reg == "rbp" || reg == "bpl")
                    throw std::runtime_error("Asm cannot clobber the compiler-managed stack or frame pointer");
                clobbers = true;
                memoryClobber |= field == "~{memory}";
            } else if (field == "=r" || field == "=&r") {
                if (!inputs.empty() || clobbers || ++outputs != 1)
                    throw std::runtime_error("Asm permits one register output before its inputs");
            } else if (field == "r" || field == "i" || (field == "0" && outputs == 1)) {
                if (clobbers) throw std::runtime_error("assembly operands must precede clobbers");
                inputs.push_back(field);
            } else throw std::runtime_error("unsupported assembly constraint '" + field + "'");
        }
        if (outputs != static_cast<size_t>(returnsValue))
            throw std::runtime_error("Asm output constraint does not match expression or statement position");
        if (memory != memoryClobber)
            throw std::runtime_error("assembly memory effects must match the explicit memory clobber");
    }
};

#endif
