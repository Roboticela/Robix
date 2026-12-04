#ifndef ROBIX_IR_H
#define ROBIX_IR_H

#include <string>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

namespace robix::ir {

enum class Ownership { Automatic, Manual, Object };
struct RegisterCleanup {
    std::string node;
    std::string context;
    std::string callback;
    Ownership ownership;
};
struct RemoveCleanup { std::string node; };
struct Unwind {};
struct FreeResource { std::string address; std::string callback; };
struct ConditionalBranch { std::string condition, accepted, rejected; };
struct ValueType { std::string robix; std::string native; };
enum class Access { Ordinary, Volatile };
struct Load {
    std::string result;
    ValueType type;
    std::string address;
    uint64_t alignment;
    Access access;
    std::string addressType = "ptr";
};
struct Store {
    ValueType type;
    std::string operand;
    std::string address;
    uint64_t alignment;
    Access access;
    std::string addressType = "ptr";
};

class Body {
    // Ownership operations retain their meaning until this body's LLVM lowering.
    // Other Edition 1 instructions still pass through the original LLVM emitter.
    using Operation = std::variant<std::string, RegisterCleanup, RemoveCleanup, Unwind, FreeResource,
                                   Load, Store, ConditionalBranch>;
    std::vector<Operation> operations;

public:
    Body& operator+=(std::string text) {
        operations.emplace_back(std::move(text));
        return *this;
    }

    template<class Type>
    void append(Type operation) { operations.emplace_back(std::move(operation)); }

    bool empty() const { return operations.empty(); }
    size_t size() const { return operations.size(); }
    void clear() { operations.clear(); }

    std::string lower() const {
        std::string code;
        for (const auto& operation : operations) {
            if (const auto* text = std::get_if<std::string>(&operation)) {
                code += *text;
            } else if (const auto* push = std::get_if<RegisterCleanup>(&operation)) {
                code += "  call void @robix.cleanup.push(ptr " + push->node + ", ptr " +
                        push->context + ", ptr " + push->callback + ")\n";
            } else if (const auto* pop = std::get_if<RemoveCleanup>(&operation)) {
                code += "  call void @robix.cleanup.remove(ptr " + pop->node + ")\n";
            } else if (const auto* release = std::get_if<FreeResource>(&operation)) {
                code += "  call void " + release->callback + "(ptr " + release->address + ")\n";
            } else if (const auto* load = std::get_if<Load>(&operation)) {
                code += "  " + load->result + " = load " +
                        (load->access == Access::Volatile ? "volatile " : "") +
                        load->type.native + ", " + load->addressType + " " + load->address +
                        (load->alignment ? ", align " + std::to_string(load->alignment) : "") + "\n";
            } else if (const auto* store = std::get_if<Store>(&operation)) {
                code += std::string("  store ") +
                        (store->access == Access::Volatile ? "volatile " : "") + store->type.native +
                        " " + store->operand + ", " + store->addressType + " " + store->address +
                        (store->alignment ? ", align " + std::to_string(store->alignment) : "") + "\n";
            } else if (const auto* branch = std::get_if<ConditionalBranch>(&operation)) {
                code += "  br i1 " + branch->condition + ", label %" + branch->accepted +
                        ", label %" + branch->rejected + "\n";
            } else {
                code += "  call void @robix.cleanup.unwind()\n";
            }
        }
        return code;
    }
};

}
#endif
