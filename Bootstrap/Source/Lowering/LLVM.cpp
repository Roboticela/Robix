#include "RobixIR.h"

namespace robix::ir {

std::string Body::lower() const {
    verify();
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

}
