#ifndef ROBIX_ASSEMBLY_EXTENSION_H
#define ROBIX_ASSEMBLY_EXTENSION_H

#include <sstream>
#include <set>
#include <initializer_list>
#include <cctype>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

struct AssemblyExtension {
    std::string constraints;
    std::vector<std::string> inputs;
    bool memory = false;
    bool readMemory = false, writeMemory = false;
    size_t outputs = 0;
    std::set<std::string> clobbered;

    static std::string registerBank(const std::string& name) {
        for (const auto family : {
                std::initializer_list<const char*>{"rax", "eax", "ax", "al", "ah"},
                {"rbx", "ebx", "bx", "bl", "bh"}, {"rcx", "ecx", "cx", "cl", "ch"},
                {"rdx", "edx", "dx", "dl", "dh"}, {"rsi", "esi", "si", "sil"},
                {"rdi", "edi", "di", "dil"}}) {
            for (const auto* alias : family)
                if (name == alias) return *family.begin();
        }
        for (int number = 8; number <= 15; ++number) {
            const auto base = "r" + std::to_string(number);
            if (name == base || name == base + "d" || name == base + "w" || name == base + "b")
                return base;
        }
        return {};
    }

    static bool frameRegister(const std::string& name) {
        return name == "sp" || name == "esp" || name == "rsp" || name == "spl" ||
               name == "bp" || name == "ebp" || name == "rbp" || name == "bpl";
    }

    static bool privilegedRegister(std::string name) {
        for (auto& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const auto bank = name.substr(0, 2);
        return name == "xcr0" || name == "msr" ||
               (name.size() > 2 && (bank == "cr" || bank == "dr" || bank == "tr") &&
                name.find_first_not_of("0123456789", 2) == std::string::npos);
    }

    void verifyOperands(const std::string& opcode, const std::string& line, size_t offset) const {
        static const std::regex operand(R"([ \t\r]*(\$[0-9]+|%[A-Za-z0-9]+|\$\$-?(0[xX][0-9a-fA-F]+|[0-9]+)|(-?(0[xX][0-9a-fA-F]+|[0-9]+))?\((\$[0-9]+|%[A-Za-z0-9]+)\))[ \t\r]*)");
        std::vector<bool> addresses;
        bool address = false;
        int depth = 0;
        size_t start = offset;
        const auto append = [&](size_t end) {
            if (!std::regex_match(line.begin() + start, line.begin() + end, operand))
                throw std::runtime_error("invalid inline assembly operand; use a declared operand, immediate, register or base address");
            addresses.push_back(address);
        };
        for (; offset < line.size(); ++offset) {
            const auto ch = line[offset];
            if (ch == '(') {
                if (depth++) throw std::runtime_error("invalid nested assembly address");
                address = true;
            } else if (ch == ')') {
                if (!depth--) throw std::runtime_error("unmatched assembly address");
            } else if (ch == ',' && !depth) {
                append(offset);
                start = offset + 1;
                address = false;
            } else if (ch == '%') {
                const auto first = ++offset;
                while (offset < line.size() && std::isalnum(static_cast<unsigned char>(line[offset]))) ++offset;
                auto name = line.substr(first, offset-- - first);
                for (auto& letter : name) letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
                if (privilegedRegister(name))
                    throw std::runtime_error("inline assembly cannot access privileged processor registers");
                if (frameRegister(name))
                    throw std::runtime_error("inline assembly cannot access the compiler-managed stack or frame pointer");
                const auto bank = registerBank(name);
                if (bank.empty() || !clobbered.count(bank))
                    throw std::runtime_error("inline assembly register %" + name + " needs a valid clobber");
            } else if (ch == '$') {
                if (offset + 1 < line.size() && line[offset + 1] == '$') {
                    ++offset;
                    continue;
                }
                size_t index = 0;
                const size_t first = ++offset;
                for (; offset < line.size() && std::isdigit(static_cast<unsigned char>(line[offset])); ++offset) {
                    index = index * 10 + (line[offset] - '0');
                    if (index >= outputs + inputs.size())
                        throw std::runtime_error("inline assembly refers to an undeclared operand");
                }
                if (offset == first) throw std::runtime_error("invalid inline assembly operand reference");
                --offset;
            }
        }
        if (depth) throw std::runtime_error("unclosed assembly address");
        if (start != std::string::npos && line.find_first_not_of(" \t\r", start) != std::string::npos)
            append(line.size());
        else if (!addresses.empty())
            throw std::runtime_error("empty assembly operand");
        const auto starts = [&](const char* prefix) { return opcode.rfind(prefix, 0) == 0; };
        const size_t required = opcode == "nop" ? 0 : starts("not") || starts("neg") || starts("bswap") ? 1 : 2;
        if (addresses.size() != required && !(starts("imul") && addresses.size() == 3))
            throw std::runtime_error("inline assembly instruction '" + opcode + "' has the wrong number of operands");
        if ((starts("add") || starts("sub") || starts("imul") || starts("and") || starts("or") || starts("xor") ||
             starts("neg") || starts("cmp") || starts("test") || starts("shl") || starts("shr") || starts("sar")) &&
            !clobbered.count("cc"))
            throw std::runtime_error("inline assembly instruction requires the ~{cc} processor-flag clobber");
        if (starts("lea")) return;
        for (size_t index = 0; index < addresses.size(); ++index) {
            if (!addresses[index]) continue;
            const bool write = index + 1 == addresses.size() && !starts("cmp") && !starts("test");
            const bool read = !write || !starts("mov");
            if ((read && !readMemory) || (write && !writeMemory))
                throw std::runtime_error("inline assembly address requires a matching memory-effect contract");
        }
    }

    void verifyTemplate(const std::string& source, bool x64) const {
        if (!x64)
            throw std::runtime_error("inline assembly requires the checked x86-64 instruction subset");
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
                verifyOperands(opcode, piece, end);
            }
        }
    }

    AssemblyExtension(const std::string& list, const std::string& effects, bool returnsValue)
        : constraints(list) {
        if (effects != "NoMemory" && effects != "ReadMemory" &&
            effects != "WriteMemory" && effects != "ReadWriteMemory")
            throw std::runtime_error("Asm requires an explicit memory-effect contract");
        memory = effects != "NoMemory";
        readMemory = effects == "ReadMemory" || effects == "ReadWriteMemory";
        writeMemory = effects == "WriteMemory" || effects == "ReadWriteMemory";

        if (!list.empty() && list.back() == ',') throw std::runtime_error("empty assembly operand constraint");
        std::istringstream fields(list);
        std::string field;
        bool clobbers = false;
        bool memoryClobber = false;
        while (std::getline(fields, field, ',')) {
            if (field.empty()) throw std::runtime_error("empty assembly operand constraint");
            if (field.rfind("~{", 0) == 0 && field.size() > 3 && field.back() == '}') {
                const auto reg = field.substr(2, field.size() - 3);
                if (privilegedRegister(reg))
                    throw std::runtime_error("Asm cannot clobber privileged processor registers");
                if (frameRegister(reg))
                    throw std::runtime_error("Asm cannot clobber the compiler-managed stack or frame pointer");
                const auto bank = reg == "cc" || reg == "memory" ? reg : registerBank(reg);
                if (bank.empty() || !clobbered.insert(bank).second)
                    throw std::runtime_error("unknown or duplicate assembly clobber '" + reg + "'");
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
