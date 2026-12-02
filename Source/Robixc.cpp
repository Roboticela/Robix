#include <algorithm>
#include <cstdint>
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
    std::map<std::string, Value> constants;
    // A parametric function body only sees its abstract type. Represent its
    // values by addresses so one checked body works for every concrete layout.
    std::string parameterType;
    size_t position = 0;
    std::string token;
    std::map<std::string, Value> locals;

    struct Field {
        std::string name;
        std::string type;
    };
    struct Class {
        std::vector<Field> fields;
        std::map<std::string, std::string> methods;
    };
    std::map<std::string, Class> classes;
    std::map<std::string, std::map<std::string, std::string>> interfaces;
    std::string definitions;
    std::string instructions;
    unsigned nextRegister = 0;

    std::string emit(const std::string& instruction) {
        const auto reg = "%v" + std::to_string(nextRegister++);
        instructions += "  " + reg + " = " + instruction + "\n";
        return reg;
    }

    static std::string irType(const std::string& name) {
        if (const char *primitive = rx_kernel_type(name.c_str())) return primitive;
        if (name == "$T" || name == "$Unary") return "ptr";
        return "%class." + name;
    }

    void advance() {
        while (position < source.size() && std::isspace(static_cast<unsigned char>(source[position])))
            ++position;
        const size_t start = position;
        if (position < source.size()) {
            const char first = source[position++];
            if (first == '"') {
                while (position < source.size() && source[position] != '"') {
                    unsigned char byte = source[position++];
                    if (byte < 32 || byte > 126 || byte == 92)
                        throw std::runtime_error("invalid bootstrap string literal");
                }
                if (position == source.size()) throw std::runtime_error("unterminated string");
                ++position;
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

    std::string type() {
        const auto name = token;
        if (name == "Function") {
            advance();
            expect("("); expect("Int32"); expect(")"); expect(":"); expect("Int32");
            return "$Unary";
        }
        if (!parameterType.empty() && name == parameterType) {
            advance();
            return "$T";
        }
        if (!rx_kernel_type(name.c_str()) && !classes.count(name))
            throw std::runtime_error("unknown type '" + name + "'");
        advance();
        return name;
    }

    Value primary() {
        const auto spelling = token;
        advance();
        if (!spelling.empty() && spelling.front() == '"') {
            auto bytes = spelling.substr(1, spelling.size() - 2);
            auto label = "@.str." + std::to_string(nextRegister++);
            definitions += label + " = private unnamed_addr constant [" +
                           std::to_string(bytes.size() + 1) + " x i8] c\"" + bytes + "\\00\"\n";
            return {"Ptr", label};
        }
        if (spelling == "True" || spelling == "False")
            return {"Bool", spelling == "True" ? "1" : "0"};
        if (!spelling.empty() && spelling.find_first_not_of("0123456789") == std::string::npos) {
            const auto number = std::stoull(spelling);
            if (number > 2147483647)
                throw std::runtime_error("literal exceeds Int32 range");
            return {"Int32", std::to_string(number)};
        }
        if (spelling == "(") {
            auto result = value();
            expect(")");
            return result;
        }
        if (spelling == "Unsafe") {
            expect("(");
            expect("Load");
            expect("(");
            auto address = typedValue("Ptr");
            expect(")");
            expect(")");
            return {"Int32", emit("load volatile i32, ptr " + address.operand + ", align 1")};
        }
        auto constant = constants.find(spelling);
        if (constant != constants.end()) return constant->second;
        auto fn = functions.find(spelling);
        if (fn != functions.end()) {
            if (infixFunctions.count(spelling)) throw std::runtime_error("expected infix use of " + spelling);
            const auto& signature = fn->second;
            if (token != "(" && token != "<") {
                if (signature.parameters != std::vector<std::string>{"Int32"} ||
                    signature.result != "Int32")
                    throw std::runtime_error("expected unary Int32 function");
                return {"$Unary", "@" + symbol(spelling)};
            }
            const bool generic = genericFunctions.count(spelling);
            std::string concrete;
            if (generic) {
                expect("<");
                concrete = type();
                expect(">");
            }
            expect("(");
            std::string args;
            for (size_t i = 0; i < signature.parameters.size(); ++i) {
                if (i) { expect(","); args += ", "; }
                const auto& formal = signature.parameters[i];
                auto arg = typedValue(formal == "$T" ? concrete : formal);
                if (formal == "$T" && concrete != "$T") {
                    auto slot = emit("alloca " + irType(concrete));
                    instructions += "  store " + irType(concrete) + " " + arg.operand + ", ptr " + slot + "\n";
                    arg.operand = slot;
                }
                args += irType(formal) + " " + arg.operand;
            }
            expect(")");
            auto result = emit("call " + irType(signature.result) + " @" + symbol(spelling) + "(" + args + ")");
            if (signature.result == "$T" && concrete != "$T")
                return {concrete, emit("load " + irType(concrete) + ", ptr " + result)};
            return {signature.result, result};
        }
        auto cls = classes.find(spelling);
        if (cls != classes.end()) {
            expect("(");
            const auto layout = irType(spelling);
            std::string object = "zeroinitializer";
            for (size_t i = 0; i < cls->second.fields.size(); ++i) {
                if (i) expect(",");
                const auto arg = typedValue(cls->second.fields[i].type);
                object = emit("insertvalue " + layout + " " + object + ", " +
                              irType(arg.type) + " " + arg.operand + ", " + std::to_string(i));
            }
            expect(")");
            return {spelling, object};
        }
        auto found = locals.find(spelling);
        if (found == locals.end())
            throw std::runtime_error("unknown value '" + spelling + "'");
        if (found->second.type == "$Unary" && token == "(") {
            advance();
            auto arg = typedValue("Int32");
            expect(")");
            return {"Int32", emit("call i32 " + found->second.operand + "(i32 " + arg.operand + ")")};
        }
        return found->second;
    }

    Value member() {
        auto receiver = primary();
        while (token == ".") {
            advance();
            const auto method = token;
            const auto cls = classes.find(receiver.type);
            if (cls == classes.end() || !cls->second.methods.count(method))
                throw std::runtime_error("unknown method '" + receiver.type + "." + method + "'");
            advance();
            expect("(");
            expect(")");
            const auto result = cls->second.methods.at(method);
            receiver = {result, emit("call " + irType(result) + " @" + receiver.type + "." +
                                     method + "(" + irType(receiver.type) + " " + receiver.operand + ")")};
        }
        return receiver;
    }

    Value value() {
        auto lhs = member();
        // Infix operations evaluate left to right, with parentheses for grouping.
        static const std::map<std::string, std::string> operations = {
            {"^", "xor"}, {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"&", "and"}, {"|", "or"}
        };
        while (operations.count(token) || infixFunctions.count(token)) {
            const auto op = token;
            advance();
            const auto rhs = member();
            if (!operations.count(op)) {
                const auto& sig = functions.at(op);
                if (lhs.type != sig.parameters[0] || rhs.type != sig.parameters[1])
                    throw std::runtime_error("operand type mismatch for " + op);
                lhs = {sig.result, emit("call " + irType(sig.result) + " @" + symbol(op) + "(" +
                                        irType(lhs.type) + " " + lhs.operand + ", " +
                                        irType(rhs.type) + " " + rhs.operand + ")")};
                continue;
            }
            const bool logical = op == "&" || op == "|" || op == "^";
            if (lhs.type != rhs.type || (lhs.type != "Int32" && !(logical && lhs.type == "Bool")))
                throw std::runtime_error("invalid operands for " + op);
            if (std::isdigit(static_cast<unsigned char>(lhs.operand.front())) &&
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
                lhs.operand = std::to_string(result);
            } else {
                lhs.operand = emit(operations.at(op) + " " + irType(lhs.type) + " " +
                                   lhs.operand + ", " + rhs.operand);
            }
        }
        return lhs;
    }

    Value typedValue(const std::string& required) {
        auto result = value();
        if (result.type != required)
            throw std::runtime_error("expected " + required + ", found " + result.type);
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

    void interfaceDeclaration() {
        expect("Interface");
        const auto name = identifier();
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
    }

    void classDeclaration() {
        advance();
        const auto name = identifier();
        if (unavailable(name))
            throw std::runtime_error("unavailable class name '" + name + "'");
        Class cls;
        std::string contract;
        if (token == ":") {
            advance();
            contract = identifier();
            if (!interfaces.count(contract))
                throw std::runtime_error("unknown interface '" + contract + "'");
        }
        expect("{");
        std::string layout;
        while (token == "Var") {
            advance();
            const auto field = identifier();
            for (const auto& existing : cls.fields)
                if (existing.name == field)
                    throw std::runtime_error("duplicate field '" + field + "'");
            expect(":");
            const auto fieldType = type();
            expect(";");
            if (!cls.fields.empty()) layout += ", ";
            layout += irType(fieldType);
            cls.fields.push_back({field, fieldType});
        }
        definitions += irType(name) + " = type { " + layout + " }\n";
        while (token == "Function") {
            advance();
            const auto method = identifier();
            expect("(");
            expect(")");
            expect(":");
            const auto resultType = type();
            if (!cls.methods.emplace(method, resultType).second)
                throw std::runtime_error("duplicate method '" + method + "'");
            expect("{");
            // Bind fields to the values stored in this invocation's receiver.
            for (size_t i = 0; i < cls.fields.size(); ++i) {
                const auto& field = cls.fields[i];
                locals.emplace(field.name, Value{field.type, emit("extractvalue " + irType(name) +
                               " %self, " + std::to_string(i))});
            }
            expect("Return");
            const auto result = typedValue(resultType);
            expect(";");
            expect("}");
            definitions += "define " + irType(resultType) + " @" + name + "." + method +
                           "(" + irType(name) + " %self) {\n" + instructions +
                           "  ret " + irType(resultType) + " " + result.operand + "\n}\n";
            instructions.clear();
            locals.clear();
        }
        expect("}");
        if (!contract.empty())
            for (const auto& [method, result] : interfaces.at(contract)) {
                const auto implementation = cls.methods.find(method);
                if (implementation == cls.methods.end() || implementation->second != result)
                    throw std::runtime_error(name + " does not implement " + contract + "." + method);
            }
        classes.emplace(name, cls);
    }

    std::set<std::string> genericFunctions;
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
        return rx_kernel_primitive(name.c_str()) || rx_reserved_word(name.c_str()) || interfaces.count(name) || classes.count(name) || functions.count(name) ||
               constants.count(name);
    }

    void functionDeclaration(bool package, bool infix = false, bool foreign = false) {
        expect("Function");
        const auto name = identifier();
        if (unavailable(name) || (package && name == "Main"))
            throw std::runtime_error("unavailable function name '" + name + "'");
        if (token == "<") {
            advance();
            parameterType = identifier();
            if (unavailable(parameterType) || parameterType == name)
                throw std::runtime_error("invalid type parameter");
            expect(">");
            genericFunctions.insert(name);
        }
        expect("(");
        Signature sig;
        std::string args;
        while (token != ")") {
            const auto param = identifier();
            expect(":");
            const auto declared = type();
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
        sig.result = type();
        if (name == "Main" && (!args.empty() || sig.result != "Int32" || !parameterType.empty()))
            throw std::runtime_error("Main must take no arguments and return Int32");
        if (sig.result == "$T" &&
            std::find(sig.parameters.begin(), sig.parameters.end(), "$T") == sig.parameters.end())
            throw std::runtime_error("generic return requires a borrowed parameter of its type");
        if (infix) registerInfix(name, sig);
        functions.emplace(name, sig);
        if (foreign) {
            if (name == "Main" || !parameterType.empty()) throw std::runtime_error("invalid extern declaration");
            expect(";");
            external.insert(name);
            definitions += "declare " + irType(sig.result) + " @" + symbol(name) + "(" + args + ")\n";
            locals.clear();
            return;
        }
        expect("{");
        statements(sig.result);
        expect("Return");
        auto result = typedValue(sig.result);
        expect(";"); expect("}");
        definitions += "define " + irType(sig.result) + " @" + symbol(name) + "(" + args + ") {\n" +
                       instructions + "  ret " + irType(sig.result) + " " + result.operand + "\n}\n";
        locals.clear();
        instructions.clear();
        parameterType.clear();
    }

    void statements(const std::string& resultType) {
        while (token == "Var" || token == "Unsafe" || token == "If" || token == "While") {
            if (token == "If" || token == "While") {
                const bool loop = token == "While";
                advance();
                const auto id = std::to_string(nextRegister++);
                auto test = "test" + id, body = "body" + id, end = "end" + id;
                instructions += "  br label %" + test + "\n" + test + ":\n";
                expect("(");
                auto predicate = typedValue("Bool");
                expect(")"); expect("{");
                instructions += "  br i1 " + predicate.operand + ", label %" + body + ", label %" + end + "\n" + body + ":\n";
                auto outer = locals;
                statements(resultType);
                if (token == "Return") {
                    advance();
                    auto result = typedValue(resultType);
                    expect(";");
                    instructions += "  ret " + irType(resultType) + " " + result.operand + "\n";
                } else instructions += "  br label %" + (loop ? test : end) + "\n";
                expect("}");
                locals = std::move(outer);
                instructions += end + ":\n";
                continue;
            }
            if (token == "Unsafe") {
                advance();
                expect("("); expect("Store"); expect("(");
                const auto address = typedValue("Ptr");
                expect(",");
                const auto data = typedValue("Int32");
                expect(")"); expect(")"); expect(";");
                instructions += "  store volatile i32 " + data.operand + ", ptr " + address.operand + ", align 1\n";
                continue;
            }
            advance();
            const auto name = identifier();
            std::string declared;
            if (token == ":") { advance(); declared = type(); }
            expect("=");
            const auto initial = declared.empty() ? value() : typedValue(declared);
            expect(";");
            if (!locals.emplace(name, initial).second)
                throw std::runtime_error("duplicate local '" + name + "'");
        }
    }

    void declarations(bool package) {
        while (!token.empty()) {
            if (token == "[") {
                advance();
                identifier();
                expect("]");
                if (token != "Class" && token != "Struct" && token != "Interface" &&
                    token != "Function" && token != "Const" && token != "Extern" && token != "[")
                    throw std::runtime_error("attribute requires a declaration");
            } else if (token == "Interface") interfaceDeclaration();
            else if (token == "Extern") {
                advance();
                functionDeclaration(package, false, true);
            } else if ((token == "Class" || token == "Struct")) classDeclaration();
            else if (token == "Function") functionDeclaration(package);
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
                if (loaded.count(name)) continue;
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
                source.assign(std::istreambuf_iterator<char>(file), {});
                rx_filename(path.c_str());
                rx_scan_names(source.data(), path.c_str());
                position = 0;
                advance();
                declarations(true);
                source = std::move(savedSource);
                token = savedToken;
                position = savedPosition;
                loading.erase(name);
                loaded.insert(name);
            } else throw std::runtime_error("unknown declaration '" + token + "'");
        }
    }

public:
    Compiler(std::istream& input, std::filesystem::path packages, const char *path)
        : source(std::istreambuf_iterator<char>(input), {}), packageRoot(std::move(packages)) {
        rx_filename(path);
        rx_scan_names(source.data(), path);
        advance();
    }

    std::string compile(bool library) {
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
    if (argc != first + 2) {
        std::cerr << "Usage: Robixc [--edition 1] [--library] source.rx output.ll\n";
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
        auto ir = Compiler(input, std::filesystem::path(argv[first]).parent_path() / "Packages", argv[first]).compile(library);
        std::ofstream output(argv[first + 1]);
        output << ir;
        output.close();
        if (!output) throw std::runtime_error("cannot write LLVM IR");
    } catch (const std::exception& error) {
        std::cerr << argv[first] << ": " << error.what() << '\n';
        return 1;
    }
}
