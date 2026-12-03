#ifndef ROBIX_ASSEMBLY_EXTENSION_H
#define ROBIX_ASSEMBLY_EXTENSION_H

#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct AssemblyExtension {
    std::string constraints;
    std::vector<std::string> inputs;
    bool memory = false;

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
