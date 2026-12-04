#ifndef ROBIX_SESSION_BINDINGS_H
#define ROBIX_SESSION_BINDINGS_H

#include <map>
#include <string>

struct SessionBindings {
    enum class BindingKind { Immutable, Mutable, Dynamic };
    struct Scalar {
        std::string type, value;
        BindingKind kind = BindingKind::Immutable;
    };

    std::string imports, declarations;
    std::map<std::string, Scalar> variables;

    size_t payloadBytes() const {
        size_t bytes = 0;
        for (const auto& item : variables) bytes += item.second.type == "Bool" ? 1 : 4;
        return bytes;
    }

    void clear() {
        variables.clear();
        declarations.clear();
        imports.clear();
    }
};

#endif
