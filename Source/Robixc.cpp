#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstring>
#include "Naming.h"
#include "Kernel.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <iostream>
#include <iterator>
#include <vector>
#include <map>
#include <stdexcept>
#include <string>

struct Value {
    std::string type;
    std::string operand;
    std::string borrowedFrom;
    bool freshOwner = false;
};

class Compiler {
    std::string source;
    std::filesystem::path packageRoot;
    std::set<std::string> loaded, loading;
    struct Signature {
        std::vector<std::string> parameters;
        std::string result;
    };
    std::map<std::string, Signature> functions;
    std::map<std::string, std::vector<std::string>> overloads;
    std::map<std::string, Value> constants;
    // A parametric function body only sees its abstract type. Represent its
    // values by addresses so one checked body works for every concrete layout.
    std::string parameterType;
    std::string activeFunction;
    size_t position = 0, tokenStart = 0;
    std::string sourcePath;
    std::map<std::string, std::string> statementSyntax;
    std::map<std::string, std::string> expressionSyntax;
    std::map<std::string, std::string> declarationSyntax;
    bool script = false;
    std::string token;
    std::map<std::string, Value> locals;
    std::map<std::string, std::string> mutableSlots;

    // Owned cells are linear bindings. Keep tombstones so an old name
    // cannot silently acquire a second meaning after release or transfer.
    struct Allocation {
        std::string name;
        std::string address;
        bool manual;
        std::string destructorCall;
    };
    std::vector<Allocation> allocations;
    size_t allocationScope = 0;
    bool allocatorDeclared = false;

    Allocation* allocation(const std::string& name) {
        for (auto& item : allocations)
            if (item.name == name) return &item;
        return nullptr;
    }

    Allocation& liveAllocation(const std::string& name) {
        auto* item = allocation(name);
        if (!item || item->address.empty() || !item->destructorCall.empty())
            throw std::runtime_error("expected a live allocation: '" + name + "'");
        return *item;
    }

    void requireCurrentScope(const Allocation& item) {
        if (&item - allocations.data() < static_cast<std::ptrdiff_t>(allocationScope))
            throw std::runtime_error("cannot transfer or release an outer allocation inside a conditional scope");
    }

    void cleanup(size_t first = 0, bool exceptional = false) {
        for (size_t index = allocations.size(); index > first; --index) {
            const auto& item = allocations[index - 1];
            if (item.address.empty()) continue;
            if (!item.destructorCall.empty()) {
                instructions += "  " + item.destructorCall + "\n";
                continue;
            }
            if (item.manual && !exceptional)
                throw std::runtime_error("manual allocation '" + item.name + "' requires Release");
            instructions += "  call void @free(ptr " + item.address + ")\n";
        }
    }

    static bool allocationInitializer(const std::string& word) {
        return word == "Own" || word == "Allocate" || word == "Move" ||
               word == "Adopt" || word == "Detach";
    }

    void initializeAllocation(const std::string& name) {
        const auto operation = token;
        advance();
        expect("(");
        if (operation == "Own" || operation == "Allocate") {
            const auto initial = typedValue("Int32");
            expect(")");
            const auto size = irType("USize");
            if (!allocatorDeclared) {
                definitions += "declare ptr @malloc(" + size + ")\ndeclare void @free(ptr)\n";
                allocatorDeclared = true;
            }
            const auto address = emit("call ptr @malloc(" + size + " 4)");
            const auto failed = emit("icmp eq ptr " + address + ", null");
            if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
            const auto id = std::to_string(nextRegister++);
            instructions += "  br i1 " + failed + ", label %allocFail" + id +
                            ", label %allocated" + id + "\nallocFail" + id + ":\n";
            cleanup(0, true);
            instructions += "  call void @llvm.trap()\n  unreachable\nallocated" + id + ":\n";
            instructions += "  store i32 " + initial.operand + ", ptr " + address + "\n";
            allocations.push_back({name, address, operation == "Allocate"});
            return;
        }
        auto& from = liveAllocation(identifier());
        requireCurrentScope(from);
        expect(")");
        if ((operation == "Adopt" && !from.manual) || (operation == "Detach" && from.manual))
            throw std::runtime_error(operation + " requires the opposite ownership strategy");
        const bool manual = operation == "Detach" || (operation == "Move" && from.manual);
        auto address = std::move(from.address);
        from.address.clear();
        allocations.push_back({name, std::move(address), manual});
    }

    struct Field {
        std::string name;
        std::string type;
        bool hidden = false;
    };
    struct Method {
        std::string result;
        std::string owner;
        bool property = false;
        bool shared = false;
        bool hidden = false;
        bool abstract = false;
        bool virtualMethod = false;
    };
    struct Class {
        std::vector<Field> fields;
        std::map<std::string, Method> methods;
        std::set<std::string> contracts;
        bool abstract = false;
        bool sealed = false;
        bool structure = false;
        bool destructor = false;
        bool constructor = false;
        std::vector<std::string> constructorParameters;
    };
    struct TypeTemplate {
        std::string parameter;
        std::string declaration;
        std::string file;
        bool contract;
    };
    std::map<std::string, TypeTemplate> typeTemplates;
    std::map<std::string, std::string> typeBindings;
    std::set<std::string> instantiating;
    std::string memberOwner;
    bool objectCounterDeclared = false;
    bool callableDeclared = false;
    std::set<std::string> callableAdapters;
    std::map<std::string, Class> classes;
    std::map<std::string, std::map<std::string, int32_t>> enums;
    std::map<std::string, std::map<std::string, std::string>> interfaces;
    std::string definitions;
    std::string instructions;
    unsigned nextRegister = 0;
    std::set<std::string> llvmIntrinsics;

    std::string emit(const std::string& instruction) {
        const auto reg = "%v" + std::to_string(nextRegister++);
        instructions += "  " + reg + " = " + instruction + "\n";
        return reg;
    }

    std::string irType(const std::string& name) {
        if (const char *primitive = rx_kernel_type(name.c_str())) return primitive;
        if (enums.count(name)) return "i32";
        if (interfaces.count(name)) return "%interface." + name;
        if (name == "Ptr?" || (name.rfind("$Ref:", 0) == 0 || name.rfind("$MutRef:", 0) == 0)) return "ptr";
        if (name == "$Unary") return "%callable";
        if (name == "$T") return "ptr";
        return "%class." + name;
    }

    std::string sourceSite() const {
        const auto cursor = source.begin() + tokenStart;
        const auto line = 1 + std::count(source.begin(), cursor, '\n');
        const auto lastLine = std::find(std::make_reverse_iterator(cursor), source.rend(), '\n');
        const auto column = std::distance(std::make_reverse_iterator(cursor), lastLine) + 1;
        return sourcePath + ":" + std::to_string(line) + ":" + std::to_string(column);
    }

    template<class Parse>
    auto expandSyntax(const std::string& canonical, Parse parse) {
        const auto site = sourceSite();
        const auto spelling = token;
        token = canonical;
        try {
            return parse();
        } catch (const std::runtime_error& error) {
            throw std::runtime_error(site + ": " + spelling + ": " + error.what());
        }
    }

    void advance() {
        while (position < source.size() && std::isspace(static_cast<unsigned char>(source[position])))
            ++position;
        const size_t start = position;
        tokenStart = start;
        if (position < source.size()) {
            const char first = source[position++];
            if ((first == '=' || first == '!') && position < source.size() && source[position] == '=') {
                ++position;
            } else if (first == 39) {
                if (position + 1 >= source.size() || source[position+1] != 39 ||
                    source[position] < 32 || source[position] > 126)
                    throw std::runtime_error("expected one printable ASCII character");
                position += 2;
            } else if (first == '"') {
                while (position < source.size() && source[position] != '"') {
                    unsigned char byte = source[position++];
                    if (byte < 32 || byte > 126 || byte == 92)
                        throw std::runtime_error("invalid bootstrap string literal");
                }
                if (position == source.size()) throw std::runtime_error("unterminated string");
                ++position;
            } else if (rx_digit(first)) {
                while (position < source.size() && rx_digit(source[position])) ++position;
                if (position + 1 < source.size() && source[position] == '.' && rx_digit(source[position+1])) {
                    ++position;
                    while (position < source.size() && rx_digit(source[position])) ++position;
                }
                if (position < source.size() && (rx_letter(source[position]) || source[position] == '_'))
                    throw std::runtime_error("invalid numeric literal");
            } else if (std::isalnum(static_cast<unsigned char>(first)) || first == '_') {
                while (position < source.size() &&
                       (std::isalnum(static_cast<unsigned char>(source[position])) || source[position] == '_'))
                    ++position;
            }
        }
        token = source.substr(start, position - start);
    }

    void expect(const std::string& expected) {
        if (token != expected)
            throw std::runtime_error("expected '" + expected + "', found '" + token + "'");
        advance();
    }

    std::string specialize(const std::string& name) {
        const auto& generic = typeTemplates.at(name);
        expect("<");
        const auto argument = type();
        expect(">");
        if (argument == "$T") throw std::runtime_error("generic type needs a concrete argument");
        const auto instance = name + "$" + (argument == "Ptr?" ? "Ptr$0" : argument);
        if (classes.count(instance) || interfaces.count(instance)) return instance;
        if (!instantiating.insert(instance).second)
            throw std::runtime_error("recursive generic layout '" + instance + "'");

        auto savedSource = std::move(source);
        auto savedPath = std::move(sourcePath);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        auto savedBindings = typeBindings;
        auto savedLocals = std::move(locals);
        auto savedSlots = std::move(mutableSlots);
        auto savedInstructions = std::move(instructions);
        instructions.clear(); locals.clear(); mutableSlots.clear();
        auto savedAllocations = std::move(allocations);
        allocations.clear();
        const auto savedScope = allocationScope;
        allocationScope = 0;
        auto savedOwner = std::move(memberOwner);
        auto savedParameter = std::move(parameterType);
        parameterType.clear();
        source = generic.declaration;
        sourcePath = generic.file;
        position = 0;
        typeBindings.clear();
        typeBindings.emplace(generic.parameter, argument);
        advance();
        if (generic.contract) interfaceDeclaration(instance);
        else classDeclaration(instance);
        instantiating.erase(instance);

        source = std::move(savedSource);
        sourcePath = std::move(savedPath);
        token = std::move(savedToken);
        position = savedPosition; tokenStart = savedStart;
        typeBindings = std::move(savedBindings);
        locals = std::move(savedLocals);
        mutableSlots = std::move(savedSlots);
        instructions = std::move(savedInstructions);
        allocations = std::move(savedAllocations);
        allocationScope = savedScope;
        memberOwner = std::move(savedOwner);
        parameterType = std::move(savedParameter);
        return instance;
    }

    void rememberTemplate(const std::string& name, size_t start, size_t headerEnd, bool contract) {
        expect("<");
        const auto parameter = identifier();
        if (unavailable(parameter) || parameter == name)
            throw std::runtime_error("invalid generic type parameter");
        expect(">");
        const auto bodyStart = tokenStart;
        while (token != "{" && !token.empty()) advance();
        expect("{");
        unsigned depth = 1;
        while (depth) {
            if (token.empty()) throw std::runtime_error("unterminated generic declaration");
            if (token == "{") ++depth;
            if (token == "}") --depth;
            const auto end = position;
            advance();
            if (!depth) {
                const auto lineBreak = start ? source.rfind('\n', start - 1) : std::string::npos;
                const auto indent = lineBreak == std::string::npos ? start : start - lineBreak - 1;
                std::string prefix(std::count(source.begin(), source.begin() + start, '\n'), '\n');
                prefix.append(indent, ' ');
                auto parameters = source.substr(headerEnd, bodyStart-headerEnd);
                for (char& byte : parameters) if (byte != '\n') byte = ' ';
                typeTemplates.emplace(name, TypeTemplate{parameter,
                    prefix + source.substr(start, headerEnd-start) + parameters +
                    source.substr(bodyStart,end-bodyStart), sourcePath, contract});
            }
        }
    }

    std::string type(bool allowVoid = false, bool allowInterface = false) {
        const auto name = token;
        if (typeBindings.count(name)) {
            advance();
            return typeBindings.at(name);
        }
        if (typeTemplates.count(name)) {
            advance();
            const auto concrete = specialize(name);
            if (!allowInterface && interfaces.count(concrete))
                throw std::runtime_error("interface types require a parameter position");
            requireCopyableType(concrete);
            return concrete;
        }
        if (name == "Function") {
            advance();
            expect("("); expect("Int32"); expect(")"); expect(":"); expect("Int32");
            declareCallable();
            return "$Unary";
        }
        if (!parameterType.empty() && name == parameterType) {
            advance();
            return "$T";
        }
        if (!rx_kernel_type(name.c_str()) && !classes.count(name) && !enums.count(name) &&
            !(allowInterface && interfaces.count(name)))
            throw std::runtime_error("unknown type '" + name + "'");
        requireCopyableType(name);
        advance();
        if (name == "Void" && !allowVoid) throw std::runtime_error("Void is only a return type");
        if (token == "?") {
            if (name != "Ptr") throw std::runtime_error("only Ptr supports nullable storage");
            advance();
            return "Ptr?";
        }
        return name;
    }

    static unsigned integerWidth(const std::string& type) {
        if (!rx_kernel_type(type.c_str())) return 0;
        if (type == "ISize" || type == "USize") return sizeof(void *) * 8;
        if (type.rfind("Int", 0) == 0) return std::stoul(type.substr(3));
        if (type.rfind("UInt", 0) == 0) return std::stoul(type.substr(4));
        return 0;
    }

    static Value integerLiteral(const std::string& type, const std::string& text, bool negative = false) {
        const auto bits = integerWidth(type);
        const auto value = std::stoull(text);
        const bool sign = type.front() == 'I';
        uint64_t limit = UINT64_MAX;
        if (sign) limit = (uint64_t{1} << (bits - 1)) - !negative;
        else if (bits < 64) limit = (uint64_t{1} << bits) - 1;
        if (value > limit || (negative && !sign))
            throw std::runtime_error("literal exceeds " + type + " range");
        return {type, (negative ? "-" : "") + std::to_string(value)};
    }

    static Value floatLiteral(const std::string& type, const std::string& text) {
        double number = std::stod(text);
        if (type == "Float32") number = static_cast<float>(number);
        if (!std::isfinite(number)) throw std::runtime_error("floating-point literal out of range");
        uint64_t bits;
        std::memcpy(&bits, &number, sizeof bits);
        char hex[19];
        std::snprintf(hex, sizeof hex, "0x%016llX", static_cast<unsigned long long>(bits));
        return {type, hex};
    }

    Value arithmetic(const std::string& opcode, const Value& left, const Value& right,
                     const std::string& policy) {
        const auto width = integerWidth(left.type);
        if (!width || left.type != right.type)
            throw std::runtime_error("integer arithmetic requires matching types");
        const auto native = irType(left.type);
        const auto operands = native + " " + left.operand + ", " + right.operand;
        if (policy == "Wrapping") return {left.type, emit(opcode + " " + operands)};

        const bool signedType = left.type.front() == 'I';
        const std::string prefix = signedType ? "s" : "u";
        if (policy == "Saturating" && opcode != "mul") {
            const auto intrinsic = "@llvm." + prefix + opcode + ".sat." + native;
            if (llvmIntrinsics.insert(intrinsic).second)
                definitions += "declare " + native + " " + intrinsic + "(" + native + ", " + native + ")\n";
            return {left.type, emit("call " + native + " " + intrinsic + "(" + native + " " +
                                    left.operand + ", " + native + " " + right.operand + ")")};
        }
        if (policy == "Saturating") {
            const auto wide = "i" + std::to_string(width * 2);
            const auto extend = signedType ? "sext " : "zext ";
            const auto a = emit(extend + native + " " + left.operand + " to " + wide);
            const auto b = emit(extend + native + " " + right.operand + " to " + wide);
            const auto product = emit("mul " + wide + " " + a + ", " + b);
            const auto max = std::to_string(signedType ? ((uint64_t{1} << (width-1))-1) :
                                            width == 64 ? UINT64_MAX : ((uint64_t{1} << width)-1));
            const auto above = emit("icmp " + prefix + "gt " + wide + " " + product + ", " + max);
            auto clamped = emit("select i1 " + above + ", " + wide + " " + max + ", " + wide + " " + product);
            if (signedType) {
                const auto min = "-" + std::to_string(uint64_t{1} << (width-1));
                const auto below = emit("icmp slt " + wide + " " + product + ", " + min);
                clamped = emit("select i1 " + below + ", " + wide + " " + min + ", " + wide + " " + clamped);
            }
            return {left.type, emit("trunc " + wide + " " + clamped + " to " + native)};
        }
        const auto intrinsic = "@llvm." + prefix + opcode + ".with.overflow." + native;
        const auto aggregate = "{ " + native + ", i1 }";
        if (llvmIntrinsics.insert(intrinsic).second)
            definitions += "declare " + aggregate + " " + intrinsic + "(" + native + ", " + native + ")\n";
        if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
        const auto pair = emit("call " + aggregate + " " + intrinsic + "(" + native + " " +
                               left.operand + ", " + native + " " + right.operand + ")");
        const auto overflow = emit("extractvalue " + aggregate + " " + pair + ", 1");
        const auto id = std::to_string(nextRegister++);
        instructions += "  br i1 " + overflow + ", label %overflow" + id + ", label %valid" + id +
                        "\noverflow" + id + ":\n  call void @llvm.trap()\n  unreachable\nvalid" + id + ":\n";
        return {left.type, emit("extractvalue " + aggregate + " " + pair + ", 0")};
    }

    static bool mutableReference(const Value& value) {
        return value.type.rfind("$MutRef:", 0) == 0;
    }

    static std::string referenceType(const Value& value) {
        if (value.borrowedFrom.empty()) throw std::runtime_error("expected a local reference");
        return value.type.substr(mutableReference(value) ? 8 : 5);
    }

    void checkBorrow(const std::string& name, bool exclusive = false) {
        for (const auto& binding : locals)
            if (binding.second.borrowedFrom == name &&
                (exclusive || mutableReference(binding.second)))
                throw std::runtime_error("conflicting access to borrowed local '" + name + "'");
    }

    void requireCopyableType(const std::string& type) {
        const auto cls = classes.find(type);
        if (cls != classes.end() && cls->second.destructor)
            throw std::runtime_error("destructible objects require an inferred local owner");
    }

    void declareCallable() {
        if (callableDeclared) return;
        definitions += "%callable = type { ptr, i32 }\n";
        callableDeclared = true;
    }

    Value callable(const std::string& name, const std::string& capture, bool bound) {
        declareCallable();
        auto target = "@" + symbol(name);
        if (!bound) {
            const auto wrapper = "@callable." + name;
            if (callableAdapters.insert(name).second)
                definitions += "define internal i32 " + wrapper + "(i32 %capture, i32 %argument) {\n"
                               "  %result = call i32 " + target + "(i32 %argument)\n  ret i32 %result\n}\n";
            target = wrapper;
        }
        const auto code = emit("insertvalue %callable zeroinitializer, ptr " + target + ", 0");
        return {"$Unary", emit("insertvalue %callable " + code + ", i32 " + capture + ", 1")};
    }

    std::string aggregate(const std::string& name, const Class& cls) {
        const auto layout = irType(name);
        std::string object = "zeroinitializer";
        for (size_t index = 0; index < cls.fields.size(); ++index) {
            if (index) expect(",");
            const auto field = typedValue(cls.fields[index].type);
            object = emit("insertvalue " + layout + " " + object + ", " + irType(field.type) +
                          " " + field.operand + ", " + std::to_string(index));
        }
        return object;
    }

    Value primary(bool statement = false) {
        const auto extension = expressionSyntax.find(token);
        if (extension != expressionSyntax.end())
            return expandSyntax(extension->second, [&] { return primary(statement); });

        auto spelling = token;
        advance();
        if (typeTemplates.count(spelling)) spelling = specialize(spelling);
        if (spelling == "Await" || spelling == "Asm")
            throw std::runtime_error(spelling + " syntax requires its execution feature");
        const auto enumeration = enums.find(spelling);
        if (enumeration != enums.end()) {
            expect(".");
            const auto name = identifier();
            const auto member = enumeration->second.find(name);
            if (member == enumeration->second.end())
                throw std::runtime_error("unknown enumeration member '" + spelling + "." + name + "'");
            return {spelling, std::to_string(member->second)};
        }
        if (!spelling.empty() && spelling.front() == '"') {
            auto bytes = spelling.substr(1, spelling.size() - 2);
            auto label = "@.str." + std::to_string(nextRegister++);
            definitions += label + " = private unnamed_addr constant [" +
                           std::to_string(bytes.size() + 1) + " x i8] c\"" + bytes + "\\00\"\n";
            return {"Ptr", label};
        }
        for (const std::string policy : {"Checked", "Wrapping", "Saturating"}) {
            for (const auto& operation : {std::pair{"Add", "add"}, std::pair{"Subtract", "sub"},
                                          std::pair{"Multiply", "mul"}}) {
                if (spelling != policy + operation.first) continue;
                expect("(");
                const auto left = value();
                expect(",");
                const auto right = value();
                expect(")");
                return arithmetic(operation.second, left, right, policy);
            }
        }
        if (spelling == "Null") return {"Ptr?", "null"};
        if (spelling == "Ref" || spelling == "MutRef") {
            expect("(");
            const auto name = identifier();
            expect(")");
            const auto found = locals.find(name);
            if (found == locals.end() || found->second.type == "$T" ||
                !found->second.borrowedFrom.empty())
                throw std::runtime_error("reference requires a concrete local value");
            const bool exclusive = spelling == "MutRef";
            if (exclusive && !mutableSlots.count(name))
                throw std::runtime_error("MutRef requires a mutable local");
            checkBorrow(name, exclusive);
            requireCopyableType(found->second.type);
            const auto type = (exclusive ? "$MutRef:" : "$Ref:") + found->second.type;
            if (mutableSlots.count(name)) return {type, mutableSlots.at(name), name};
            const auto layout = irType(found->second.type);
            const auto slot = emit("alloca " + layout);
            instructions += "  store " + layout + " " + found->second.operand + ", ptr " + slot + "\n";
            return {type, slot, name};
        }
        if (spelling == "ReadRef") {
            expect("(");
            const auto reference = value();
            expect(")");
            const auto type = referenceType(reference);
            return {type, emit("load " + irType(type) + ", ptr " + reference.operand)};
        }
        if (spelling == "Bind") {
            expect("(");
            const auto function = identifier();
            const auto found = functions.find(function);
            if (found == functions.end() || overloads.count(function) || infixFunctions.count(function) ||
                constantGenerics.count(function) || genericFunctions.count(function) ||
                found->second.parameters != std::vector<std::string>{"Int32", "Int32"} ||
                found->second.result != "Int32")
                throw std::runtime_error("Bind requires a concrete Function(Int32, Int32): Int32");
            expect(",");
            const auto capture = typedValue("Int32");
            expect(")");
            return callable(function, capture.operand, true);
        }
        if (spelling == "SameObject") {
            expect("(");
            const auto left = objectIdentity(value());
            expect(",");
            const auto right = objectIdentity(value());
            expect(")");
            return {"Bool", emit("icmp eq i64 " + left + ", " + right)};
        }
        if (spelling == "SameAddress") {
            expect("(");
            auto left = typedValue("Ptr");
            expect(",");
            auto right = typedValue("Ptr");
            expect(")");
            return {"Bool", emit("icmp eq ptr " + left.operand + ", " + right.operand)};
        }
        if (spelling == "Some") {
            expect("(");
            auto pointer = typedValue("Ptr");
            expect(")");
            return {"Ptr?", pointer.operand};
        }
        if (spelling == "Require") {
            expect("(");
            const auto pointer = typedValue("Ptr?");
            expect(")");
            const auto absent = emit("icmp eq ptr " + pointer.operand + ", null");
            if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
            const auto id = std::to_string(nextRegister++);
            instructions += "  br i1 " + absent + ", label %absent" + id + ", label %present" + id +
                            "\nabsent" + id + ":\n  call void @llvm.trap()\n  unreachable\npresent" + id + ":\n";
            return {"Ptr", pointer.operand};
        }
        if (spelling == "String") {
            expect("(");
            if (token.empty() || token.front() != '"')
                throw std::runtime_error("String requires a literal");
            auto text = primary();
            expect(")");
            text.type = "String";
            return text;
        }
        if (!spelling.empty() && spelling.front() == 39)
            return {"Char", std::to_string(static_cast<unsigned char>(spelling[1]))};
        if (integerWidth(spelling) || spelling == "Float32" || spelling == "Float64") {
            expect("(");
            bool negative = token == "-";
            if (negative) advance();
            auto number = token;
            if (number.empty() || number.find_first_not_of("0123456789.") != std::string::npos)
                throw std::runtime_error("expected a numeric literal");
            advance();
            expect(")");
            if (!integerWidth(spelling)) return floatLiteral(spelling, (negative ? "-" : "") + number);
            if (number.find('.') != std::string::npos) throw std::runtime_error("expected integer literal");
            return integerLiteral(spelling, number, negative);
        }
        if (spelling == "-") {
            auto number = token;
            if (number.empty() || number.find_first_not_of("0123456789") != std::string::npos)
                throw std::runtime_error("expected integer literal after unary minus");
            advance();
            return integerLiteral("Int32", number, true);
        }
        if (spelling == "True" || spelling == "False")
            return {"Bool", spelling == "True" ? "1" : "0"};
        if (!spelling.empty() && spelling.find_first_not_of("0123456789") == std::string::npos) {
            return integerLiteral("Int32", spelling);
        }
        if (!spelling.empty() && rx_digit(spelling.front()) && spelling.find('.') != std::string::npos)
            return floatLiteral("Float64", spelling);
        if (spelling == "(") {
            auto result = value();
            expect(")");
            return result;
        }
        if (spelling == "ReadCell") {
            expect("(");
            const auto address = liveAllocation(identifier()).address;
            expect(")");
            return {"Int32", emit("load i32, ptr " + address)};
        }
        if (allocation(spelling) && !locals.count(spelling))
            throw std::runtime_error("allocation '" + spelling + "' requires an explicit ownership operation");
        if (spelling == "Unsafe") {
            expect("(");
            if (token == "Address") {
                advance();
                expect("(");
                const auto address = liveAllocation(identifier()).address;
                expect(")"); expect(")");
                return {"Ptr", address};
            }
            expect("Load");
            expect("(");
            auto address = typedValue("Ptr");
            expect(")");
            expect(")");
            return {"Int32", emit("load volatile i32, ptr " + address.operand + ", align 1")};
        }
        auto constant = constants.find(spelling);
        if (constant != constants.end()) return constant->second;
        if (overloads.count(spelling)) {
            expect("(");
            std::vector<Value> arguments;
            std::vector<std::string> argumentTypes;
            while (token != ")") {
                arguments.push_back(value());
                argumentTypes.push_back(arguments.back().type);
                if (token != ",") break;
                advance();
                if (token == ")") throw std::runtime_error("expected overload argument");
            }
            expect(")");
            for (const auto& candidate : overloads.at(spelling)) {
                const auto& signature = functions.at(candidate);
                if (signature.parameters != argumentTypes) continue;
                std::string operands;
                for (const auto& argument : arguments) {
                    if (!operands.empty()) operands += ", ";
                    operands += irType(argument.type) + " " + argument.operand;
                }
                return {signature.result, emit("call " + irType(signature.result) + " @" +
                                                symbol(candidate) + "(" + operands + ")")};
            }
            throw std::runtime_error("no exact overload of '" + spelling + "' matches argument types");
        }
        auto fn = functions.find(spelling);
        if (fn != functions.end()) {
            if (infixFunctions.count(spelling)) throw std::runtime_error("expected infix use of " + spelling);
            const auto& signature = fn->second;
            if (token != "(" && token != "<") {
                if (constantGenerics.count(spelling) || signature.parameters != std::vector<std::string>{"Int32"} ||
                    signature.result != "Int32")
                    throw std::runtime_error("expected unary Int32 function");
                return callable(spelling, "0", false);
            }
            const bool generic = genericFunctions.count(spelling);
            std::string concrete, constantArgument;
            if (constantGenerics.count(spelling)) {
                expect("<");
                const auto argument = typedValue("Int32");
                if (argument.operand.find_first_not_of("-0123456789") != std::string::npos)
                    throw std::runtime_error("constant generic argument must be a compile-time Int32");
                constantArgument = "i32 " + argument.operand;
                expect(">");
            } else if (generic) {
                expect("<");
                concrete = type();
                if (integerGenerics.count(spelling) && !integerWidth(concrete) &&
                    !(concrete == "$T" && integerGenerics.count(activeFunction)))
                    throw std::runtime_error(spelling + " requires an Integer type argument");
                expect(">");
            }
            expect("(");
            std::string args = constantArgument;
            for (size_t i = 0; i < signature.parameters.size(); ++i) {
                if (i) expect(",");
                if (!args.empty()) args += ", ";
                const auto& formal = signature.parameters[i];
                auto arg = interfaces.count(formal) ? interfaceArgument(formal) :
                           typedValue(formal == "$T" ? concrete : formal);
                if (formal == "$T" && concrete != "$T") {
                    auto slot = emit("alloca " + irType(concrete));
                    instructions += "  store " + irType(concrete) + " " + arg.operand + ", ptr " + slot + "\n";
                    arg.operand = slot;
                }
                args += irType(formal) + " " + arg.operand;
            }
            expect(")");
            const auto call = "call " + irType(signature.result) + " @" + symbol(spelling) + "(" + args + ")";
            if (signature.result == "Void") {
                if (!statement) throw std::runtime_error("Void call requires statement position");
                instructions += "  " + call + "\n";
                return {"Void", ""};
            }
            auto result = emit(call);
            if (signature.result == "$T" && concrete != "$T")
                return {concrete, emit("load " + irType(concrete) + ", ptr " + result)};
            return {signature.result, result};
        }
        auto cls = classes.find(spelling);
        if (cls != classes.end()) {
            if (token == ".") {
                advance();
                const auto name = identifier();
                const auto method = cls->second.methods.find(name);
                if (method == cls->second.methods.end() || !method->second.shared)
                    throw std::runtime_error("unknown static member '" + spelling + "." + name + "'");
                checkAccess(method->second.owner, method->second.hidden);
                if (!method->second.property) { expect("("); expect(")"); }
                const auto& result = method->second.result;
                return {result, emit("call " + irType(result) + " @" + method->second.owner +
                                     "." + name + "()")};
            }
            if (cls->second.abstract)
                throw std::runtime_error("cannot construct abstract class '" + spelling + "'");
            expect("(");
            const auto layout = irType(spelling);
            std::string object;
            if (cls->second.constructor) {
                std::string arguments;
                for (const auto& parameter : cls->second.constructorParameters) {
                    if (!arguments.empty()) { expect(","); arguments += ", "; }
                    auto arg = typedValue(parameter);
                    arguments += irType(parameter) + " " + arg.operand;
                }
                object = emit("call " + layout + " @" + spelling + ".$constructor(" + arguments + ")");
            } else object = aggregate(spelling, cls->second);
            expect(")");
            if (!cls->second.structure) {
                if (!objectCounterDeclared) {
                    definitions += "@.object_counter = internal global i64 0, align 8\n";
                    objectCounterDeclared = true;
                }
                const auto id = emit("atomicrmw add ptr @.object_counter, i64 1 monotonic, align 8");
                object = emit("insertvalue " + layout + " " + object + ", i64 " + id + ", " +
                              std::to_string(cls->second.fields.size()));
            }
            return {spelling, object, {}, cls->second.destructor};
        }
        auto found = locals.find(spelling);
        if (found == locals.end())
            throw std::runtime_error("unknown value '" + spelling + "'");
        checkBorrow(spelling);
        if (found->second.type == "$Unary" && token == "(") {
            advance();
            auto arg = typedValue("Int32");
            expect(")");
            const auto code = emit("extractvalue %callable " + found->second.operand + ", 0");
            const auto capture = emit("extractvalue %callable " + found->second.operand + ", 1");
            return {"Int32", emit("call i32 " + code + "(i32 " + capture + ", i32 " + arg.operand + ")")};
        }
        if (mutableSlots.count(spelling))
            return {found->second.type, emit("load " + irType(found->second.type) +
                                             ", ptr " + mutableSlots.at(spelling))};
        return found->second;
    }

    std::string thunkName(const std::string& concrete, const std::string& method) {
        return "@interface." + concrete + "." + method;
    }

    Value interfaceArgument(const std::string& contract) {
        auto receiver = value();
        if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before borrowing it");
        if (receiver.type == contract) return receiver;
        const auto cls = classes.find(receiver.type);
        if (cls == classes.end() || !cls->second.contracts.count(contract))
            throw std::runtime_error("expected implementation of " + contract + ", found " + receiver.type);
        const auto concrete = irType(receiver.type);
        const auto slot = emit("alloca " + concrete);
        instructions += "  store " + concrete + " " + receiver.operand + ", ptr " + slot + "\n";
        const auto layout = irType(contract);
        auto view = emit("insertvalue " + layout + " zeroinitializer, ptr " + slot + ", 0");
        size_t index = 1;
        for (const auto& entry : interfaces.at(contract))
            view = emit("insertvalue " + layout + " " + view + ", ptr " +
                        thunkName(receiver.type, entry.first) + ", " + std::to_string(index++));
        return {contract, view};
    }

    Value equalValues(const Value& left, const Value& right) {
        if (left.type != right.type) throw std::runtime_error("equality requires matching types");
        const auto cls = classes.find(left.type);
        const auto layout = irType(left.type);
        if (cls != classes.end() && cls->second.structure) {
            std::string equal = "1";
            for (size_t index = 0; index < cls->second.fields.size(); ++index) {
                const auto tail = ", " + std::to_string(index);
                const auto& field = cls->second.fields[index];
                const auto a = emit("extractvalue " + layout + " " + left.operand + tail);
                const auto b = emit("extractvalue " + layout + " " + right.operand + tail);
                equal = emit("and i1 " + equal + ", " + equalValues({field.type, a}, {field.type, b}).operand);
            }
            return {"Bool", equal};
        }
        const bool floating = left.type == "Float32" || left.type == "Float64";
        if (!floating && !integerWidth(left.type) && left.type != "Bool" &&
            left.type != "Char" && left.type != "Ptr?" && !enums.count(left.type))
            throw std::runtime_error("value equality is unavailable for " + left.type);
        return {"Bool", emit(std::string(floating ? "fcmp oeq " : "icmp eq ") + layout +
                             " " + left.operand + ", " + right.operand)};
    }

    std::string objectIdentity(const Value& object) {
        if (object.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
        const auto cls = classes.find(object.type);
        if (cls == classes.end() || cls->second.structure)
            throw std::runtime_error("SameObject requires class instances");
        return emit("extractvalue " + irType(object.type) + " " + object.operand +
                    ", " + std::to_string(cls->second.fields.size()));
    }

    void checkAccess(const std::string& owner, bool hidden) {
        if (hidden && memberOwner != owner)
            throw std::runtime_error("private member of '" + owner + "'");
    }

    std::string asBase(const Value& receiver, const std::string& base) {
        if (receiver.type == base) return receiver.operand;
        std::string value = "zeroinitializer";
        const auto layout = irType(base);
        for (size_t index = 0; index < classes.at(base).fields.size(); ++index) {
            const auto field = emit("extractvalue " + irType(receiver.type) + " " +
                                    receiver.operand + ", " + std::to_string(index));
            value = emit("insertvalue " + layout + " " + value + ", " +
                         irType(classes.at(base).fields[index].type) + " " + field +
                         ", " + std::to_string(index));
        }
        const auto identity = objectIdentity(receiver);
        value = emit("insertvalue " + layout + " " + value + ", i64 " + identity + ", " +
                     std::to_string(classes.at(base).fields.size()));
        return value;
    }

    Value member() {
        auto receiver = primary();
        while (token == "." || (token == "(" && classes.count(receiver.type))) {
            if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
            const bool callable = token == "(";
            if (!callable) advance();
            const auto name = callable ? "Call" : identifier();
            if (interfaces.count(receiver.type)) {
                const auto& declarations = interfaces.at(receiver.type);
                const auto method = declarations.find(name);
                if (method == declarations.end()) throw std::runtime_error("unknown interface method '" + name + "'");
                expect("("); expect(")");
                const auto layout = irType(receiver.type);
                const auto context = emit("extractvalue " + layout + " " + receiver.operand + ", 0");
                const auto index = std::distance(declarations.begin(), method) + 1;
                const auto target = emit("extractvalue " + layout + " " + receiver.operand + ", " +
                                         std::to_string(index));
                receiver = {method->second, emit("call " + irType(method->second) + " " +
                                                 target + "(ptr " + context + ")")};
                continue;
            }
            const auto cls = classes.find(receiver.type);
            if (cls == classes.end())
                throw std::runtime_error("unknown member '" + receiver.type + "." + name + "'");
            const auto method = cls->second.methods.find(name);
            if (method == cls->second.methods.end() && !callable && token != "(") {
                bool found = false;
                for (size_t index = 0; index < cls->second.fields.size(); ++index) {
                    const auto& field = cls->second.fields[index];
                    if (field.name != name) continue;
                    if (field.hidden) throw std::runtime_error("private field '" + name + "'");
                    receiver = {field.type, emit("extractvalue " + irType(receiver.type) +
                                                 " " + receiver.operand + ", " + std::to_string(index))};
                    found = true;
                    break;
                }
                if (found) continue;
            }
            if (method == cls->second.methods.end() || method->second.shared || method->second.abstract)
                throw std::runtime_error("unknown method '" + receiver.type + "." + name + "'");
            const auto& declaration = method->second;
            checkAccess(declaration.owner, declaration.hidden);
            if (!declaration.property) { expect("("); expect(")"); }
            const auto operand = asBase(receiver, declaration.owner);
            receiver = {declaration.result, emit("call " + irType(declaration.result) + " @" +
                        declaration.owner + "." + name + "(" + irType(declaration.owner) +
                        " " + operand + ")")};
        }
        return receiver;
    }

    Value value() {
        auto lhs = member();
        // Infix operations evaluate left to right, with parentheses for grouping.
        static const std::map<std::string, std::string> operations = {
            {"^", "xor"}, {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"&", "and"}, {"|", "or"}, {"==", "eq"}, {"!=", "ne"}
        };
        while (operations.count(token) || infixFunctions.count(token)) {
            const auto op = token;
            const auto operatorSite = infixFunctions.count(op) ? sourceSite() : std::string{};
            const auto rhs = infixFunctions.count(op) ?
                expandSyntax(op, [&] { advance(); return member(); }) :
                [&] { advance(); return member(); }();
            if (!operations.count(op)) {
                const auto& sig = functions.at(op);
                if (lhs.type != sig.parameters[0] || rhs.type != sig.parameters[1])
                    throw std::runtime_error(operatorSite + ": operand type mismatch for " + op);
                lhs = {sig.result, emit("call " + irType(sig.result) + " @" + symbol(op) + "(" +
                                        irType(lhs.type) + " " + lhs.operand + ", " +
                                        irType(rhs.type) + " " + rhs.operand + ")")};
                continue;
            }
            if (op == "==" || op == "!=") {
                lhs = equalValues(lhs, rhs);
                if (op == "!=") lhs.operand = emit("xor i1 " + lhs.operand + ", 1");
                continue;
            }
            if ((lhs.type == "Float32" || lhs.type == "Float64") && lhs.type == rhs.type &&
                (op == "+" || op == "-" || op == "*")) {
                lhs.operand = emit("f" + operations.at(op) + " " + irType(lhs.type) +
                                   " " + lhs.operand + ", " + rhs.operand);
                continue;
            }
            const bool logical = op == "&" || op == "|" || op == "^";
            if (lhs.type != rhs.type || (!integerWidth(lhs.type) && !(logical && lhs.type == "Bool")))
                throw std::runtime_error("invalid operands for " + op);
            if (!logical) {
                if (lhs.type == "Int32" && lhs.operand.find_first_not_of("-0123456789") == std::string::npos &&
                    rhs.operand.find_first_not_of("-0123456789") == std::string::npos) {
                    const auto left = std::stoll(lhs.operand);
                    const auto right = std::stoll(rhs.operand);
                    const auto result = op == "+" ? left + right : op == "-" ? left - right : left * right;
                    if (result < INT32_MIN || result > INT32_MAX)
                        throw std::runtime_error("Int32 arithmetic overflow");
                    lhs.operand = std::to_string(result);
                } else lhs = arithmetic(operations.at(op), lhs, rhs, "Checked");
                continue;
            }
            if ((lhs.type == "Int32" || lhs.type == "Bool") &&
                std::isdigit(static_cast<unsigned char>(lhs.operand.front())) &&
                std::isdigit(static_cast<unsigned char>(rhs.operand.front()))) {
                const auto left = static_cast<uint32_t>(std::stoul(lhs.operand));
                const auto right = static_cast<uint32_t>(std::stoul(rhs.operand));
                uint32_t result;
                if (op == "+") result = left + right;
                else if (op == "-") result = left - right;
                else if (op == "*") result = left * right;
                else if (op == "&") result = left & right;
                else if (op == "|") result = left | right;
                else result = left ^ right;
                const auto signedResult = result <= INT32_MAX ? int64_t(result) :
                    int64_t(result) - (int64_t{1} << 32);
                lhs.operand = std::to_string(signedResult);
            } else {
                lhs.operand = emit(operations.at(op) + " " + irType(lhs.type) + " " +
                                   lhs.operand + ", " + rhs.operand);
            }
        }
        return lhs;
    }

    Value typedValue(const std::string& required) {
        const auto origin = expressionSyntax.count(token) ? sourceSite() + ": " + token + ": " : "";
        auto result = value();
        if (result.freshOwner) throw std::runtime_error("destructible objects require an inferred local owner");
        if (result.type != required)
            throw std::runtime_error(origin + "expected " + required + ", found " + result.type);
        return result;
    }

    std::string identifier() {
        const auto name = token;
        if (name.empty() || !(rx_letter(name.front()) || name.front() == '_'))
            throw std::runtime_error("invalid declaration name '" + name + "'");
        if (rx_reserved_word(name.c_str()))
            throw std::runtime_error("reserved keyword '" + name + "'");
        advance();
        return name;
    }

    void enumDeclaration() {
        expect("Enum");
        const auto name = identifier();
        if (unavailable(name)) throw std::runtime_error("unavailable enum name '" + name + "'");
        expect("{");
        std::map<std::string, int32_t> members;
        int64_t next = 0;
        while (token != "}") {
            const auto member = identifier();
            if (token == "=") {
                advance();
                const auto initial = typedValue("Int32");
                if (!instructions.empty() ||
                    initial.operand.find_first_not_of("-0123456789") != std::string::npos)
                    throw std::runtime_error("enum member requires a compile-time Int32 value");
                next = std::stoll(initial.operand);
            }
            if (next > INT32_MAX) throw std::runtime_error("enumeration member value exceeds Int32");
            if (!members.emplace(member, static_cast<int32_t>(next++)).second)
                throw std::runtime_error("duplicate enumeration member '" + member + "'");
            if (token == "}") break;
            expect(",");
        }
        expect("}");
        if (members.empty()) throw std::runtime_error("enumeration requires at least one member");
        enums.emplace(name, std::move(members));
    }

    void interfaceDeclaration(const std::string& instance = {}) {
        const auto start = tokenStart;
        expect("Interface");
        const auto declared = identifier();
        const auto name = instance.empty() ? declared : instance;
        if (instance.empty() && token == "<") {
            if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");
            rememberTemplate(name, start, tokenStart, true);
            return;
        }
        if (unavailable(name)) throw std::runtime_error("unavailable interface name '" + name + "'");
        auto& methods = interfaces[name];
        expect("{");
        while (token != "}") {
            expect("Function");
            const auto method = identifier();
            expect("("); expect(")"); expect(":");
            if (!methods.emplace(method, type()).second)
                throw std::runtime_error("duplicate interface method '" + method + "'");
            expect(";");
        }
        expect("}");
        std::string layout = "ptr";
        for (size_t index = 0; index < methods.size(); ++index) layout += ", ptr";
        definitions += irType(name) + " = type { " + layout + " }\n";
    }

    std::string lifecycleDeclaration(const std::string& name, Class& cls, size_t inheritedFields) {
        const bool constructor = token == "Constructor";
        advance();
        if (cls.structure || cls.abstract)
            throw std::runtime_error("lifecycle members require a concrete class");
        bool& declared = constructor ? cls.constructor : cls.destructor;
        if (declared) throw std::runtime_error("duplicate lifecycle member");
        declared = true;
        expect("(");
        std::string arguments;
        if (constructor) {
            while (token != ")") {
                const auto parameter = identifier();
                expect(":");
                const auto parameterType = type();
                const auto operand = "%arg." + parameter;
                if (!locals.emplace(parameter, Value{parameterType, operand}).second)
                    throw std::runtime_error("duplicate constructor parameter");
                cls.constructorParameters.push_back(parameterType);
                if (!arguments.empty()) arguments += ", ";
                arguments += irType(parameterType) + " " + operand;
                if (token != ",") break;
                advance();
                if (token == ")") throw std::runtime_error("expected constructor parameter");
            }
        } else {
            arguments = irType(name) + " %self";
            for (size_t index = 0; index < cls.fields.size(); ++index) {
                const auto& field = cls.fields[index];
                if (field.hidden && index < inheritedFields) continue;
                locals.emplace(field.name, Value{field.type, emit("extractvalue " + irType(name) +
                               " %self, " + std::to_string(index))});
            }
        }
        expect(")"); expect("{");
        memberOwner = name;
        // Constructor initialization publishes one complete aggregate.
        // Destructors use the ordinary Void statement and return verifier.
        if (!constructor) statements("Void");
        expect("Return");
        std::string result = "void";
        if (constructor) {
            expect("Fields"); expect("(");
            result = irType(name) + " " + aggregate(name, cls);
            expect(")");
        }
        expect(";"); expect("}");
        cleanup();
        allocations.clear();
        const auto body = "define internal " + (constructor ? irType(name) : "void") + " @" +
                          name + (constructor ? ".$constructor(" : ".$destructor(") + arguments +
                          ") {\n" + instructions + "  ret " + result + "\n}\n";
        memberOwner.clear();
        instructions.clear();
        locals.clear();
        mutableSlots.clear();
        return body;
    }

    void classDeclaration(const std::string& instance = {}) {
        const auto start = tokenStart;
        const bool abstract = token == "Abstract";
        const bool sealed = token == "Sealed";
        if (abstract || sealed) advance();
        const bool structure = token == "Struct";
        if ((abstract || sealed) && token != "Class")
            throw std::runtime_error("Abstract and Sealed require Class");
        advance();
        const auto declared = identifier();
        const auto name = instance.empty() ? declared : instance;
        if (instance.empty() && token == "<") {
            if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");
            rememberTemplate(name, start, tokenStart, false);
            return;
        }
        if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");

        Class cls;
        cls.abstract = abstract;
        cls.sealed = sealed;
        cls.structure = structure;
        if (token == ":") {
            advance();
            auto readParent = [&] {
                auto parent = identifier();
                return typeTemplates.count(parent) ? specialize(parent) : parent;
            };
            auto parent = readParent();
            if (classes.count(parent)) {
                const auto& base = classes.at(parent);
                if (structure || base.structure || base.sealed || base.destructor)
                    throw std::runtime_error("cannot inherit from '" + parent + "'");
                cls.fields = base.fields;
                cls.methods = base.methods;
                cls.contracts = base.contracts;
                parent.clear();
                if (token == ",") { advance(); parent = readParent(); }
            }
            while (!parent.empty()) {
                if (!interfaces.count(parent))
                    throw std::runtime_error("unknown interface '" + parent + "'");
                if (!cls.contracts.insert(parent).second)
                    throw std::runtime_error("duplicate interface '" + parent + "'");
                if (token != ",") break;
                advance();
                parent = readParent();
            }
        }
        expect("{");
        const auto inheritedFieldCount = cls.fields.size();
        std::string bodies;
        bool fieldsFinished = false;
        while (token != "}") {
            if (token == "Constructor" || token == "Destructor") {
                fieldsFinished = true;
                bodies += lifecycleDeclaration(name, cls, inheritedFieldCount);
                continue;
            }
            const bool hidden = token == "Private";
            const bool explicitAccess = hidden || token == "Public";
            if (explicitAccess) advance();
            const bool shared = token == "Static";
            if (shared) advance();
            if (token == "Var") {
                if (fieldsFinished || shared) throw std::runtime_error("instance fields must precede methods");
                advance();
                const auto field = identifier();
                for (const auto& existing : cls.fields)
                    if (existing.name == field)
                        throw std::runtime_error("duplicate field '" + field + "'");
                expect(":");
                auto fieldType = type();
                expect(";");
                cls.fields.push_back({field, fieldType, hidden});
                continue;
            }
            fieldsFinished = true;
            const bool overrideMethod = token == "Override";
            const bool abstractMethod = token == "Abstract";
            const bool virtualMethod = token == "Virtual" || abstractMethod || overrideMethod;
            if (virtualMethod) advance();
            if (virtualMethod && (shared || hidden || structure || (abstractMethod && !abstract)))
                throw std::runtime_error("invalid virtual method modifier");
            const bool property = token == "Property";
            expect(property ? "Property" : "Function");
            const auto method = identifier();
            if (!property) { expect("("); expect(")"); }
            expect(":");
            const auto result = type();
            auto inherited = cls.methods.find(method);
            if (overrideMethod) {
                if (inherited == cls.methods.end() || inherited->second.owner == name ||
                    !inherited->second.virtualMethod || inherited->second.result != result ||
                    inherited->second.property != property)
                    throw std::runtime_error("no matching virtual member to override: " + method);
            } else if (inherited != cls.methods.end()) {
                throw std::runtime_error("duplicate member or missing Override: " + method);
            }
            for (const auto& field : cls.fields)
                if (field.name == method) throw std::runtime_error("member conflicts with field '" + method + "'");
            cls.methods[method] = {result, name, property, shared, hidden, abstractMethod, virtualMethod};
            if (abstractMethod) { expect(";"); continue; }
            expect("{");
            memberOwner = name;
            if (!shared) {
                for (size_t index = 0; index < cls.fields.size(); ++index) {
                    const auto& field = cls.fields[index];
                    // Inherited private fields remain part of the layout but are not in scope.
                    if (field.hidden && index < inheritedFieldCount) continue;
                    locals.emplace(field.name, Value{field.type, emit("extractvalue " + irType(name) +
                                   " %self, " + std::to_string(index))});
                }
            }
            statements(result);
            expect("Return");
            auto returned = typedValue(result);
            expect(";"); expect("}");
            cleanup();
            allocations.clear();
            bodies += "define " + irType(result) + " @" + name + "." + method + "(" +
                      (shared ? "" : irType(name) + " %self") + ") {\n" + instructions +
                      "  ret " + irType(result) + " " + returned.operand + "\n}\n";
            memberOwner.clear();
            instructions.clear();
            locals.clear();
            mutableSlots.clear();
        }
        expect("}");
        for (const auto& [method, declaration] : cls.methods)
            if (declaration.abstract && !abstract)
                throw std::runtime_error(name + " must override abstract member " + method);
        for (const auto& contract : cls.contracts)
            for (const auto& [method, result] : interfaces.at(contract)) {
                const auto implementation = cls.methods.find(method);
                if (implementation == cls.methods.end() || implementation->second.result != result ||
                    implementation->second.shared || implementation->second.property || implementation->second.hidden)
                    throw std::runtime_error(name + " does not implement " + contract + "." + method);
            }
        std::string layout;
        for (const auto& field : cls.fields) {
            if (!layout.empty()) layout += ", ";
            layout += irType(field.type);
        }
        if (!structure) layout += layout.empty() ? "i64" : ", i64";
        definitions += irType(name) + " = type { " + layout + " }\n" + bodies;
        const auto& stored = classes.emplace(name, std::move(cls)).first->second;
        if (stored.abstract) return;
        std::set<std::string> emitted;
        for (const auto& contract : stored.contracts)
            for (const auto& [method, result] : interfaces.at(contract)) {
                if (!emitted.insert(method).second) continue;
                const auto& implementation = stored.methods.at(method);
                Value receiver{name, emit("load " + irType(name) + ", ptr %context")};
                const auto operand = asBase(receiver, implementation.owner);
                const auto value = emit("call " + irType(result) + " @" + implementation.owner +
                                        "." + method + "(" + irType(implementation.owner) + " " + operand + ")");
                definitions += "define internal " + irType(result) + " " + thunkName(name, method) +
                               "(ptr %context) {\n" + instructions + "  ret " + irType(result) +
                               " " + value + "\n}\n";
                instructions.clear();
            }
    }

    std::set<std::string> genericFunctions;
    std::set<std::string> integerGenerics;
    std::set<std::string> constantGenerics;
    std::set<std::string> infixFunctions;

    void registerInfix(const std::string& name, const Signature& signature) {
        if (!parameterType.empty() || signature.parameters.size() != 2)
            throw std::runtime_error("infix functions require two concrete operands");
        infixFunctions.insert(name);
    }

    std::set<std::string> external;
    std::string symbol(const std::string& name) const {
        if (external.count(name)) return "rx_" + name;
        return name == "Main" ? "main" : "Robix." + name;
    }

    bool unavailable(const std::string& name) const {
        return statementSyntax.count(name) || expressionSyntax.count(name) ||
               declarationSyntax.count(name) || rx_kernel_primitive(name.c_str()) || rx_reserved_word(name.c_str()) || typeTemplates.count(name) || enums.count(name) || interfaces.count(name) || classes.count(name) || functions.count(name) ||
               constants.count(name);
    }

    void functionDeclaration(bool package, bool infix = false, bool foreign = false, bool overload = false) {
        expect("Function");
        const auto declaredName = identifier();
        auto name = declaredName;
        if (overload) {
            if (declaredName == "Main" || !functions.count(declaredName) || external.count(declaredName) ||
                genericFunctions.count(declaredName) || constantGenerics.count(declaredName) ||
                infixFunctions.count(declaredName) || functions.at(declaredName).result == "Void")
                throw std::runtime_error("Overload requires an existing concrete value-returning function");
            auto& group = overloads[declaredName];
            if (group.empty()) group.push_back(declaredName);
            name += "$" + std::to_string(group.size());
            if (token == "<") throw std::runtime_error("generic overload declarations are unsupported");
        }
        activeFunction = name;
        if (unavailable(name) || (package && name == "Main"))
            throw std::runtime_error("unavailable function name '" + name + "'");
        std::string constantParameter;
        if (token == "<") {
            advance();
            if (token == "Const") {
                if (foreign || infix || name == "Main") throw std::runtime_error("invalid constant generic declaration");
                advance();
                constantParameter = identifier();
                expect(":"); expect("Int32"); expect(">");
                constantGenerics.insert(name);
                locals.emplace(constantParameter, Value{"Int32", "%const"});
            } else {
                parameterType = identifier();
                if (unavailable(parameterType) || parameterType == name)
                    throw std::runtime_error("invalid type parameter");
                if (token == ":") {
                    advance();
                    expect("Integer");
                    integerGenerics.insert(name);
                }
                expect(">");
                genericFunctions.insert(name);
            }
        }
        expect("(");
        Signature sig;
        std::string args;
        while (token != ")") {
            const auto param = identifier();
            expect(":");
            const auto declared = type(false, !foreign);
            const auto operand = "%arg." + param;
            if (!locals.emplace(param, Value{declared, operand}).second)
                throw std::runtime_error("duplicate parameter '" + param + "'");
            sig.parameters.push_back(declared);
            args += irType(declared) + " " + operand;
            if (token != ",") break;
            advance();
            if (token == ")") throw std::runtime_error("expected parameter");
            args += ", ";
        }
        expect(")");
        expect(":");
        sig.result = type(true);
        if (!constantParameter.empty()) args = "i32 %const" + (args.empty() ? "" : ", " + args);
        if (name == "Main" && (!args.empty() || sig.result != "Int32" || !parameterType.empty()))
            throw std::runtime_error("Main must take no arguments and return Int32");
        if (sig.result == "$T" &&
            std::find(sig.parameters.begin(), sig.parameters.end(), "$T") == sig.parameters.end())
            throw std::runtime_error("generic return requires a borrowed parameter of its type");
        if (infix) registerInfix(name, sig);
        if (overload) {
            if (sig.result == "Void") throw std::runtime_error("overloads must return a value");
            auto& group = overloads.at(declaredName);
            for (const auto& candidate : group)
                if (functions.at(candidate).parameters == sig.parameters)
                    throw std::runtime_error("duplicate overload signature for '" + declaredName + "'");
            group.push_back(name);
        }
        functions.emplace(name, sig);
        if (foreign) {
            if (name == "Main" || !parameterType.empty()) throw std::runtime_error("invalid extern declaration");
            expect(";");
            activeFunction.clear();
            external.insert(name);
            definitions += "declare " + irType(sig.result) + " @" + symbol(name) + "(" + args + ")\n";
            locals.clear();
            return;
        }
        expect("{");
        statements(sig.result);
        expect("Return");
        std::string returned = irType(sig.result);
        if (sig.result != "Void") returned += " " + typedValue(sig.result).operand;
        expect(";"); expect("}");
        cleanup();
        allocations.clear();
        definitions += "define " + irType(sig.result) + " @" + symbol(name) + "(" + args + ") {\n" +
                       instructions + "  ret " + returned + "\n}\n";
        locals.clear();
        mutableSlots.clear();
        instructions.clear();
        parameterType.clear();
        activeFunction.clear();
    }

    void statements(const std::string& resultType) {
        while (token == "Var" || token == "Mut" || token == "Async" || token == "Await" ||
               token == "Asm" || token == "Release" || token == "WriteCell" ||
               token == "WriteRef" || (functions.count(token) && functions.at(token).result == "Void") ||
               mutableSlots.count(token) || token == "Unsafe" || token == "If" || token == "While" ||
               statementSyntax.count(token))
            statement(resultType);
    }

    void statement(const std::string& resultType) {
        if (token == "Async" || token == "Await" || token == "Asm")
            throw std::runtime_error(token + " syntax requires its execution feature");
        const auto extension = statementSyntax.find(token);
        if (extension != statementSyntax.end())
            return expandSyntax(extension->second, [&] { statement(resultType); });
        if (token == "If" || token == "While") {
            const bool loop = token == "While";
            advance();
            const auto id = std::to_string(nextRegister++);
            auto test = "test" + id, body = "body" + id, end = "end" + id;
            instructions += "  br label %" + test + "\n" + test + ":\n";
            expect("(");
            const auto predicate = typedValue("Bool");
            expect(")"); expect("{");
            instructions += "  br i1 " + predicate.operand + ", label %" + body + ", label %" + end + "\n" + body + ":\n";
            auto outer = locals;
            auto outerSlots = mutableSlots;
            const auto outerScope = allocationScope;
            allocationScope = allocations.size();
            statements(resultType);
            if (token == "Return") {
                advance();
                auto returned = irType(resultType);
                if (resultType != "Void") returned += " " + typedValue(resultType).operand;
                expect(";");
                cleanup();
                instructions += "  ret " + returned + "\n";
            } else {
                cleanup(allocationScope);
                instructions += "  br label %" + (loop ? test : end) + "\n";
            }
            allocations.resize(allocationScope);
            allocationScope = outerScope;
            expect("}");
            locals = std::move(outer);
            mutableSlots = std::move(outerSlots);
            instructions += end + ":\n";
            return;
        }
        if (token == "WriteRef") {
            advance();
            expect("(");
            const auto name = identifier();
            const auto found = locals.find(name);
            if (found == locals.end() || !mutableReference(found->second))
                throw std::runtime_error("WriteRef requires a mutable reference binding");
            expect(",");
            const auto data = typedValue(referenceType(found->second));
            expect(")"); expect(";");
            instructions += "  store " + irType(data.type) + " " + data.operand +
                            ", ptr " + found->second.operand + "\n";
            return;
        }
        if (token == "Release" || token == "WriteCell") {
            const bool release = token == "Release";
            advance();
            expect("(");
            auto& item = liveAllocation(identifier());
            if (release) {
                requireCurrentScope(item);
                if (!item.manual) throw std::runtime_error("Release requires a manual allocation");
                instructions += "  call void @free(ptr " + item.address + ")\n";
                item.address.clear();
            } else {
                expect(",");
                const auto data = typedValue("Int32");
                instructions += "  store i32 " + data.operand + ", ptr " + item.address + "\n";
            }
            expect(")"); expect(";");
            return;
        }
        if (token == "Unsafe") {
            advance();
            expect("("); expect("Store"); expect("(");
            const auto address = typedValue("Ptr");
            expect(",");
            const auto data = typedValue("Int32");
            expect(")"); expect(")"); expect(";");
            instructions += "  store volatile i32 " + data.operand + ", ptr " + address.operand + ", align 1\n";
            return;
        }
        if (functions.count(token) && functions.at(token).result == "Void") {
            if (primary(true).type != "Void") throw std::runtime_error("expected a Void call");
            expect(";");
            return;
        }
        if (mutableSlots.count(token)) {
            const auto name = identifier();
            checkBorrow(name);
            expect("=");
            const auto data = typedValue(locals.at(name).type);
            expect(";");
            instructions += "  store " + irType(data.type) + " " + data.operand +
                            ", ptr " + mutableSlots.at(name) + "\n";
            return;
        }
        const bool writable = token == "Mut";
        if (writable) advance();
        expect("Var");
        const auto name = identifier();
        std::string declared;
        if (token == ":") { advance(); declared = type(); }
        expect("=");
        if (locals.count(name) || allocation(name))
            throw std::runtime_error("duplicate local '" + name + "'");
        if (allocationInitializer(token)) {
            if (writable || !declared.empty())
                throw std::runtime_error("allocation bindings require an inferred immutable Var");
            initializeAllocation(name);
            expect(";");
            return;
        }
        const bool newBorrow = token == "MutRef";
        const auto initial = declared.empty() ? value() : typedValue(declared);
        if (classes.count(initial.type) && classes.at(initial.type).destructor) {
            if (!initial.freshOwner || writable || !declared.empty())
                throw std::runtime_error("destructible objects require a fresh immutable local owner");
            allocations.push_back({name, initial.operand, false,
                                   "call void @" + initial.type + ".$destructor(" +
                                   irType(initial.type) + " " + initial.operand + ")"});
            locals.emplace(name, Value{initial.type, initial.operand});
            expect(";");
            return;
        }
        if (mutableReference(initial) && !newBorrow)
            throw std::runtime_error("mutable references cannot be copied");
        expect(";");
        if (!locals.emplace(name, initial).second)
            throw std::runtime_error("duplicate local '" + name + "'");
        if (writable) {
            if (!initial.borrowedFrom.empty())
                throw std::runtime_error("references require immutable bindings");
            if (initial.type == "$Unary")
                throw std::runtime_error("mutable callable values are unsupported");
            const auto slot = emit("alloca " + irType(initial.type));
            instructions += "  store " + irType(initial.type) + " " + initial.operand +
                            ", ptr " + slot + "\n";
            mutableSlots.emplace(name, slot);
        }
    }

    void declarations(bool package) {
        while (!token.empty()) declaration(package);
    }

    void declaration(bool package) {
        const auto extension = declarationSyntax.find(token);
        if (extension != declarationSyntax.end())
            return expandSyntax(extension->second, [&] { declaration(package); });
        if (token == "[") {
            advance();
            identifier();
            expect("]");
            if (token != "Class" && token != "Struct" && token != "Interface" &&
                token != "Abstract" && token != "Sealed" && token != "Enum" &&
                token != "Function" && token != "Const" && token != "Extern" && token != "[")
                throw std::runtime_error("attribute requires a declaration");
        } else if (token == "Interface") interfaceDeclaration();
        else if (token == "Enum") enumDeclaration();
        else if (token == "Async" || token == "Await" || token == "Asm")
            throw std::runtime_error(token + " syntax requires its execution feature");
        else if (token == "Extern") {
            advance();
            functionDeclaration(package, false, true);
        } else if ((token == "Class" || token == "Struct" || token == "Abstract" || token == "Sealed")) classDeclaration();
        else if (token == "Overload") {
            advance();
            functionDeclaration(package, false, false, true);
        }
        else if (token == "Function") functionDeclaration(package);
        else if (package && token == "Syntax") {
            advance();
            auto name = identifier();
            if (unavailable(name) || name == "Syntax" ||
                name == "Infix" || name == "Extern" || name == "Mut")
                throw std::runtime_error("conflicting syntax name '" + name + "'");
            expect("=");
            auto target = token;
            advance();
            expect(";");
            if (target == "If" || target == "While" || target == "Mut" || target == "Var")
                statementSyntax.emplace(name, target);
            else if (target == "Const" || target == "Function" || target == "Struct")
                declarationSyntax.emplace(name, target);
            else if (functions.count(target) && !infixFunctions.count(target) &&
                     target != "Main" && functions.at(target).result != "Void")
                expressionSyntax.emplace(name, target);
            else throw std::runtime_error("unsupported syntax template '" + target + "'");
        }
        else if (package && token == "Infix") {
            advance();
            functionDeclaration(true, true);
        }
        else if (token == "Const") {
            advance();
            auto name = identifier();
            if (unavailable(name)) throw std::runtime_error("duplicate or reserved constant '" + name + "'");
            expect("=");
            auto initial = value();
            if (!instructions.empty() || (initial.type != "Int32" && initial.type != "Bool"))
                throw std::runtime_error("expected a compile-time scalar expression");
            expect(";");
            constants.emplace(name, initial);
        } else if (token == "Import") {
            advance();
            auto name = identifier();
            expect(";");
            if (loaded.count(name)) return;
            if (!loading.insert(name).second) throw std::runtime_error("cyclic import: " + name);
            const auto filename = name + ".rx";
            bool exact = false;
            std::string nearMatch;
            if (std::filesystem::is_directory(packageRoot)) {
                for (const auto& entry : std::filesystem::directory_iterator(packageRoot)) {
                    const auto candidate = entry.path().filename().string();
                    if (candidate == filename) { exact = true; break; }
                    if (rx_equal_fold(candidate.c_str(), filename.c_str())) nearMatch = candidate;
                }
            }
            if (!exact && !nearMatch.empty())
                std::cerr << "warning [03.18] import '" << name << "' differs in case from " << nearMatch << "\n";
            if (!exact) throw std::runtime_error("cannot open package " + name + " with that exact spelling");
            const auto path = (packageRoot / filename).string();
            std::ifstream file(path);
            if (!file) throw std::runtime_error("cannot open package " + name);
            auto savedSource = std::move(source);
            auto savedToken = token;
            auto savedPosition = position;
            auto savedStart = tokenStart;
            auto savedPath = sourcePath;
            sourcePath = path;
            source.assign(std::istreambuf_iterator<char>(file), {});
            rx_filename(path.c_str());
            rx_scan_names(source.data(), path.c_str());
            position = 0;
            advance();
            declarations(true);
            source = std::move(savedSource);
            token = savedToken;
            position = savedPosition;
            tokenStart = savedStart;
            sourcePath = std::move(savedPath);
            loading.erase(name);
            loaded.insert(name);
        } else if (script && !package &&
                   (token == "Var" || token == "Mut" || token == "Return" || token == "If" ||
                    token == "While" || token == "Unsafe" || statementSyntax.count(token))) {
            if (functions.count("Main")) throw std::runtime_error("script statements conflict with Main");
            statements("Int32");
            std::string result = "0";
            if (token == "Return") {
                advance();
                result = typedValue("Int32").operand;
                expect(";");
            }
            expect("");
            functions.emplace("Main", Signature{{}, "Int32"});
            cleanup();
            allocations.clear();
            definitions += "define i32 @main() {\n" + instructions + "  ret i32 " + result + "\n}\n";
        } else throw std::runtime_error("unknown declaration '" + token + "'");
    }

public:
    Compiler(std::istream& input, std::filesystem::path packages, const char *path)
        : source(std::istreambuf_iterator<char>(input), {}), packageRoot(std::move(packages)) {
        sourcePath = path;
        rx_filename(path);
        rx_scan_names(source.data(), path);
        advance();
    }

    std::string compile(bool library, bool scriptProfile) {
        script = scriptProfile;
        declarations(false);
        if (!library && !functions.count("Main")) throw std::runtime_error("missing Main function");
        return definitions;
    }
};

int main(int argc, char** argv) {
    int first = 1;
    if (argc >= 3 && std::string(argv[1]) == "--edition") {
        if (std::string(argv[2]) != "1") {
            std::cerr << "Unsupported Robix edition\n";
            return 1;
        }
        first = 3;
    }
    const bool library = first < argc && std::string(argv[first]) == "--library";
    if (library) ++first;
    const bool script = first < argc && std::string(argv[first]) == "--script";
    if (script) ++first;
    if (argc != first + 2) {
        std::cerr << "Usage: Robixc [--edition 1] [--library] [--script] source.rx output.ll\n";
        return 1;
    }
    try {
        const auto path = std::filesystem::absolute(argv[first]).lexically_normal();
        if (path.extension()==".rxu" || path.extension()==".rx3d")
            throw std::runtime_error("reserved for future development");
        if (path.extension()!=".rx") throw std::runtime_error("source requires .rx or .test.rx");
        const std::filesystem::path destination(argv[first+1]);
        if (destination.extension()!=".ll") throw std::runtime_error("IR output requires .ll");
        if (std::filesystem::is_symlink(destination) ||
            (std::filesystem::exists(destination) && std::filesystem::hard_link_count(destination)>1))
            throw std::runtime_error("refusing to overwrite linked IR output");
        for (auto dir=path.parent_path(); !dir.empty(); dir=dir.parent_path()) {
            bool found=false;
            for (const auto& entry : std::filesystem::directory_iterator(dir)) {
                if (entry.path().extension()==".rxp" && entry.is_regular_file()) {
                    rx_project(path.generic_string().c_str(), entry.path().generic_string().c_str());
                    found=true;
                }
            }
            if (found || dir==dir.root_path()) break;
        }
        std::ifstream input(argv[first]);
        if (!input) throw std::runtime_error("cannot open source");
        auto ir = Compiler(input, std::filesystem::path(argv[first]).parent_path() / "Packages", argv[first]).compile(library, script);
        std::ofstream output(argv[first + 1]);
        output << ir;
        output.close();
        if (!output) throw std::runtime_error("cannot write LLVM IR");
    } catch (const std::exception& error) {
        std::cerr << argv[first] << ": " << error.what() << '\n';
        return 1;
    }
}
