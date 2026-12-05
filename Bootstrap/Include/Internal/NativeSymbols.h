#ifndef ROBIX_NATIVE_SYMBOLS_H
#define ROBIX_NATIVE_SYMBOLS_H

#include <charconv>
#include <string>
#include <string_view>
#include <vector>

namespace robix::nativeSymbol {

inline std::string external(const std::string& name) { return "rx_" + name; }

inline std::string function(const std::string& name) {
    return name.find('.') == std::string::npos ? "Robix." + name : name;
}

inline std::string qualified(const std::string& scope, const std::string& leaf) {
    return scope.empty() ? leaf : scope + "." + leaf;
}

inline std::string member(const std::string& owner, const std::string& name) {
    return qualified(owner, name);
}

inline std::string typeKey(const std::string& type) {
    std::string key;
    for (const char part : type) {
        if (part == '?') key += "$0";
        else key += part;
    }
    return key;
}

inline std::string typeArguments(const std::vector<std::string>& types) {
    std::string key = "$" + std::to_string(types.size());
    for (const auto& type : types) {
        const auto spelling = typeKey(type);
        key += "$" + std::to_string(spelling.size()) + "$" + spelling;
    }
    return key;
}

inline std::string overload(const std::string& name, const std::vector<std::string>& parameters) {
    return function(name) + ".$overload" + typeArguments(parameters);
}

inline std::string specialization(const std::string& name, const std::vector<std::string>& parameters) {
    return name + typeArguments(parameters);
}

inline std::string constructor(const std::string& owner, size_t index) {
    return member(owner, "$constructor." + std::to_string(index));
}

inline std::string destructor(const std::string& owner, bool body = false) {
    return member(owner, body ? "$destructor.body" : "$destructor");
}

inline std::string unwind(const std::string& owner) { return member(owner, "$unwind"); }

inline bool foreignName(const std::string& name) {
    constexpr const char* initial = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_";
    return !name.empty() && name.find_first_of(initial) == 0 &&
           name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789.$") == std::string::npos &&
           name.rfind("llvm.", 0) != 0 && name.rfind("robix.", 0) != 0 && name != "main";
}

inline std::string packaged(const std::string& name, const std::string& package, const std::string& family) {
    return name + ".$pkg$" + std::to_string(package.size()) + "$" + family;
}

inline std::string binarySignature(std::vector<std::string> parameters, const std::string& result) {
    parameters.push_back(result);
    return ".$signature" + typeArguments(parameters);
}

inline bool readNumber(std::string_view& name, size_t& number) {
    if (name.empty() || name.front() != '$') return false;
    const char* first = name.data() + 1;
    const auto parsed = std::from_chars(first, name.data() + name.size(), number);
    if (parsed.ec != std::errc{} || (parsed.ptr - first > 1 && *first == '0')) return false;
    name.remove_prefix(parsed.ptr - name.data());
    return true;
}

inline bool readTypes(std::string_view& name, std::vector<std::string_view>& arguments) {
    size_t count;
    if (!readNumber(name, count) || count > 1024) return false;
    for (size_t index = 0; index < count; ++index) {
        size_t length;
        if (!readNumber(name, length) || !length || name.empty() || name.front() != '$' || length > name.size() - 1)
            return false;
        arguments.push_back(name.substr(1, length));
        name.remove_prefix(length + 1);
    }
    return true;
}

inline std::string displayType(std::string_view name, unsigned depth = 0);

inline std::string displayArguments(const std::vector<std::string_view>& arguments, unsigned depth = 0) {
    std::string display;
    for (const auto type : arguments) {
        if (!display.empty()) display += ", ";
        display += displayType(type, depth + 1);
    }
    return display;
}

inline std::string displayType(std::string_view name, unsigned depth) {
    if (depth == 32) return std::string(name);
    if (name.size() > 8 && name.substr(0, 5) == "$Ptr$" && name[6] == '$' && name.back() == '$') {
        const auto space = name[5] == '0' ? std::string{} : ", " + std::string(1, name[5]);
        return "Ptr<" + displayType(name.substr(7, name.size() - 8), depth + 1) + space + ">";
    }
    const auto marker = name.find('$');
    if (marker != std::string_view::npos && marker) {
        auto suffix = name.substr(marker);
        std::vector<std::string_view> arguments;
        if (readTypes(suffix, arguments) && !arguments.empty() &&
            (suffix.empty() || suffix.front() == '.' || suffix == "$0"))
            return std::string(name.substr(0, marker)) + "<" + displayArguments(arguments, depth) + ">" +
                   (suffix == "$0" ? "?" : std::string(suffix));
    }
    if (name.size() >= 2 && name.substr(name.size() - 2) == "$0")
        return displayType(name.substr(0, name.size() - 2), depth + 1) + "?";
    return std::string(name);
}

inline std::string demangle(std::string name) {
    if (name.size() >= 2 && name.front() == '"' && name.back() == '"') name = name.substr(1, name.size() - 2);
    const auto package = name.find(".$pkg$");
    const auto signature = name.find(".$signature");
    std::vector<std::string_view> signatureTypes;
    std::string signatureDisplay;
    if (signature != std::string::npos) {
        std::string_view types(name.data() + signature + 11, name.size() - signature - 11);
        if (readTypes(types, signatureTypes) && types.empty() && !signatureTypes.empty()) {
            const auto result = displayType(signatureTypes.back());
            signatureTypes.pop_back();
            signatureDisplay = "(" + displayArguments(signatureTypes) + ") -> " + result;
            name.resize(signature);
        }
    }
    if (package != std::string::npos) name.resize(package);
    const auto overloaded = name.find(".$overload");
    if (overloaded != std::string::npos) {
        std::string_view arguments(name.data() + overloaded + 10, name.size() - overloaded - 10);
        std::vector<std::string_view> types;
        if (readTypes(arguments, types) && arguments.empty()) {
            if (signatureDisplay.empty()) signatureDisplay = "(" + displayArguments(types) + ")";
            name.resize(overloaded);
        }
    }
    if (const auto constructor = name.find(".$constructor."); constructor != std::string::npos)
        return displayType(std::string_view(name).substr(0, constructor)) + ".Constructor";
    if (const auto destructor = name.find(".$destructor"); destructor != std::string::npos)
        return displayType(std::string_view(name).substr(0, destructor)) + ".Destructor";
    if (name.size() > 8 && name.compare(name.size() - 8, 8, ".$unwind") == 0)
        return displayType(std::string_view(name).substr(0, name.size() - 8)) + ".Destructor [unwind]";
    if (package == std::string::npos && name.rfind("Robix.", 0) == 0 && name.find('.', 6) == std::string::npos)
        name.erase(0, 6);
    return displayType(name) + signatureDisplay;
}

}

#endif
