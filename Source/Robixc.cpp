#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <sstream>
#include "Naming.h"
#include "Kernel.h"
#include "Diagnostic.h"
#include "Lexer.h"
#include "ToolchainLayout.h"
#include "CoreExitCodes.h"
#include "Package.h"
#include "MemoryGrowth.h"
#include "RobixIR.h"
#include "AssemblyExtension.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <iostream>
#include <iterator>
#include <limits>
#include <cmath>
#include <vector>
#include <map>
#include <stdexcept>
#include <string>

struct Value {
    std::string type;
    std::string operand;
    std::string borrowedFrom;
    bool freshOwner = false;
    std::string currentType;
    std::string narrowedBinding, narrowedType;
};

class Compiler {
    std::string source;
    std::map<std::string, std::string> literalBytes;
    std::filesystem::path packageRoot;
    std::filesystem::path standardPackages;
    std::set<std::string> loaded, loading;
    size_t tokensRead = 0, syntaxExpansions = 0, syntaxDepth = 0, importedBytes = 0;
    std::set<std::string> threadSafeExternals;
    std::set<std::string> foreignContracts;
    bool trustedBootstrap = false;
    std::set<std::string> verifiedSources;
    bool readingTestSubject = false;
    std::set<std::string> packagePrefixes, packageBlocks;
    std::set<std::string> trustedPackages;
    std::map<std::string, std::string> packageVersions;
    struct ImportScope {
        std::set<std::string> packages, qualified, wildcards;
        std::map<std::string, std::string> aliases, syntax;
        std::map<std::string, std::set<std::string>> selected;
    };
    std::map<std::string, ImportScope> imports;
    std::set<std::string> privateNames;
    std::vector<std::string> importStack;
    std::map<std::string, std::string> extensionOwners;
    std::string packageScope, activePackage, standalonePackage, legacyPackage;
    bool namespacedImports = false;
    bool inPackageModule = false;
    struct ExtensionPolicy {
        bool contracted = false;
        bool privileged = false;
        size_t registrations = 0;
    };
    std::map<std::string, ExtensionPolicy> packageExtensions;
    struct Validator {
        std::string check;
        uint64_t limit = 0;
    };
    std::map<std::string, Validator> packageValidators, packageAttributes;
    std::vector<std::string> appliedAttributes;
    struct Signature {
        std::vector<std::string> parameters;
        std::string result;
        std::string thrown;
        std::vector<std::string> names;
        std::vector<Value> defaults;
        bool variadic = false;
    };
    std::map<std::string, Signature> functions;
    std::set<std::string> forwardFunctions;
    std::map<std::string, std::vector<std::string>> overloads;
    std::map<std::string, Value> constants;
    struct ConstantFunction {
        std::vector<std::string> parameters;
        std::string expression, file, scope, package, legacy;
        size_t line = 0, column = 0;
    };
    std::map<std::string, ConstantFunction> constantFunctions;
    bool constantContext = false, constantBody = false;
    size_t constantDepth = 0;
    size_t expressionDepth = 0;
    size_t conditionalExpressionDepth = 0;
    struct ConditionalExpression {
        size_t& depth;
        explicit ConditionalExpression(size_t& value) : depth(value) { ++depth; }
        ~ConditionalExpression() { --depth; }
    };
    size_t blockDepth = 0;
    size_t conditionalDepth = 0;
    bool constantGenericArgument = false;
    // A parametric function body only sees its abstract type. Represent its
    // values by addresses so one checked body works for every concrete layout.
    std::string parameterType;
    std::string activeFunction;
    size_t position = 0, tokenStart = 0;
    std::string sourcePath;
    size_t sourceLineOffset = 0, sourceColumnOffset = 0;
    bool diagnosticRecords = false;
    bool runtimeDiagnostics = false;
    bool warnRawExit = false;
    bool scriptEntry = false, scriptExitWarned = false;
    unsigned exitSettings = RobixExitAuto;
    bool coreImported = false;
    struct ExitEntry {
        uint32_t code;
        std::string name, message, platform;
        bool customized = false;
    };
    std::map<std::string, ExitEntry> exitEntries;
    std::set<std::string> exitCatalogs;
    std::map<std::pair<std::string, uint32_t>, robix::SourceSpan> exitNumbers;
    std::string terminationHandler;
    bool terminationUsed = false, exitLayoutDeclared = false;
    std::string traceFrame;
    std::string functionThrows;
    struct CatchTarget {
        std::string type, slot, label;
        size_t allocationCount;
    };
    std::vector<CatchTarget> catchTargets;
    struct LoopTarget {
        std::string next, end;
        size_t allocationDepth;
        bool breaks = false, continues = false;
    };
    std::vector<LoopTarget> loopTargets;
    std::map<std::string, robix::SourceSpan> syntaxOrigins;
    std::map<std::string, robix::Diagnostic> packageDiagnostics;
    std::map<std::string, std::string> statementSyntax;
    std::map<std::string, std::string> expressionSyntax;
    std::map<std::string, std::string> declarationSyntax;
    bool script = false;
    bool freestanding = false;
    std::string allocatorMode;
    bool unsafeForeignCall = false;
    bool hardwarePermission = false;
    bool nativeHardwareUsed = false;
    std::string inspectSession;
    std::map<std::string, std::string> callingConventions;
    std::map<std::string, std::string> executableSections;
    std::set<std::string> interruptHandlers;
    std::map<std::string, std::string> assemblyOwnership;
    std::set<std::string> directForeignCalls;
    std::map<std::string, std::pair<std::string, unsigned>> dmaContracts;
    std::map<std::string, uint64_t> localMemoryBudgets;
    std::set<std::string> noAllocationContracts;
    std::map<std::string, std::string> growthRisks;
    std::string token;
    std::map<std::string, Value> locals;
    std::map<std::string, std::string> mutableSlots;
    struct LetStorage {
        std::string layout, payload;
        std::set<std::string> types, sources;
    };
    std::map<std::string, LetStorage> letStorage;
    std::map<std::string, unsigned> letTags;
    std::set<std::string> letOwners;
    bool letRuntime = false, letCopies = false;

    // Owned cells are linear bindings. Keep tombstones so an old name
    // cannot silently acquire a second meaning after release or transfer.
    struct Allocation {
        std::string name;
        std::string address;
        bool manual;
        std::string destructorCall;
        std::string release = "@free";
        std::string kind = "cell";
        std::string cleanupNode;
        int32_t capacity = 0;
        std::string extent;
        std::string bytes;
        robix::SourceSpan origin;
        std::vector<robix::RelatedLocation> ownershipTrace;
    };
    std::vector<Allocation> allocations;
    size_t allocationScope = 0;
    bool allocatorDeclared = false;
    std::map<std::string, std::pair<std::string, std::string>> allocators;
    std::set<std::string> allocatorCallbacks;
    std::set<std::string> unsafeExternals;
    std::set<std::string> memoryServices;

    Allocation* allocation(const std::string& name) {
        for (auto& item : allocations)
            if (item.name == name) return &item;
        return nullptr;
    }

    Allocation& liveAllocation(const std::string& name) {
        auto* item = allocation(name);
        if (!item || item->address.empty() || !item->destructorCall.empty() || (item->kind != "cell" && item->kind != "field")) {
            auto issue = error("Ownership001", "Invalid allocation access", "expected a live allocation: '" + name + "'");
            if (item) {
                if (item->origin.line) issue.related.push_back({"Allocation originated here", item->origin});
                issue.related.insert(issue.related.end(), item->ownershipTrace.begin(), item->ownershipTrace.end());
            }
            throw robix::DiagnosticFailure(std::move(issue));
        }
        return *item;
    }

    void requireCurrentScope(const Allocation& item) {
        checkCellBorrow(item.name, true);
        if (item.kind == "field") throw std::runtime_error("cannot transfer a borrowed resource field");
        if (&item - allocations.data() < static_cast<std::ptrdiff_t>(allocationScope))
            throw std::runtime_error("cannot transfer or release an outer allocation inside a conditional scope");
    }

    bool cleanupRuntimeDeclared = false;

    void declareCleanupRuntime() {
        if (cleanupRuntimeDeclared) return;
        cleanupRuntimeDeclared = true;
        definitions += "%robix.cleanup = type { ptr, ptr, ptr }\n@robix.cleanup.head = internal ";
        if (!freestanding) definitions += "thread_local ";
        definitions += R"(global ptr null

define internal void @robix.cleanup.push(ptr %node, ptr %context, ptr %action) {
  %head = load ptr, ptr @robix.cleanup.head
  %data = getelementptr %robix.cleanup, ptr %node, i32 0, i32 1
  %callback = getelementptr %robix.cleanup, ptr %node, i32 0, i32 2
  store ptr %head, ptr %node
  store ptr %context, ptr %data
  store ptr %action, ptr %callback
  store ptr %node, ptr @robix.cleanup.head
  ret void
}

define internal void @robix.cleanup.remove(ptr %node) {
entry:
  br label %scan
scan:
  %link = phi ptr [ @robix.cleanup.head, %entry ], [ %current, %next ]
  %current = load ptr, ptr %link
  %found = icmp eq ptr %current, %node
  br i1 %found, label %remove, label %next
next:
  %empty = icmp eq ptr %current, null
  br i1 %empty, label %done, label %scan
remove:
  %successor = load ptr, ptr %node
  store ptr %successor, ptr %link
  br label %done
done:
  ret void
}

define internal void @robix.cleanup.unwind() {
entry:
  br label %next
next:
  %node = load ptr, ptr @robix.cleanup.head
  %empty = icmp eq ptr %node, null
  br i1 %empty, label %done, label %release
release:
  %successor = load ptr, ptr %node
  %data = getelementptr %robix.cleanup, ptr %node, i32 0, i32 1
  %callback = getelementptr %robix.cleanup, ptr %node, i32 0, i32 2
  %context = load ptr, ptr %data
  %action = load ptr, ptr %callback
  store ptr %successor, ptr @robix.cleanup.head
  call void %action(ptr %context)
  br label %next
done:
  ret void
}
)";
    }

    std::string reserveEntry(const std::string& layout, uint64_t alignment = 0) {
        const auto name = "%slot" + std::to_string(nextRegister++);
        entryStorage += "  " + name + " = alloca " + layout +
                        (alignment ? ", align " + std::to_string(alignment) : "") + "\n";
        return name;
    }

    void unregisterCleanup(const Allocation& item) {
        if (!item.cleanupNode.empty())
            instructions.append(robix::ir::RemoveCleanup{item.cleanupNode});
    }

    void trackAllocation(Allocation item, const std::string& objectType = {}) {
        if (!item.origin.line) item.origin = sourceSpan();
        if (item.kind != "field" && item.kind != "buffer") {
            declareCleanupRuntime();
            auto context = item.address;
            auto action = item.release;
            if (!objectType.empty()) {
                const auto layout = irType(objectType);
                context = reserveEntry(layout);
                instructions += "  store " + layout + " " + item.address + ", ptr " + context + "\n";
                action = "@" + objectType + ".$unwind";
            }
            if (item.cleanupNode.empty()) item.cleanupNode = reserveEntry("%robix.cleanup");
            auto ownership = !objectType.empty() ? robix::ir::Ownership::Object :
                             item.manual ? robix::ir::Ownership::Manual : robix::ir::Ownership::Automatic;
            instructions.append(robix::ir::RegisterCleanup{item.cleanupNode, context, action, ownership});
        }
        allocations.push_back(std::move(item));
    }

    void releaseAllocation(const Allocation& item) {
        unregisterCleanup(item);
        if (!item.destructorCall.empty()) instructions += "  " + item.destructorCall + "\n";
        else instructions.append(robix::ir::FreeResource{item.address, item.release});
    }

    void cleanup(size_t first = 0) {
        for (size_t index = allocations.size(); index > first; --index) {
            const auto& item = allocations[index - 1];
            if (item.address.empty() || item.kind == "field" || item.kind == "buffer") continue;
            if (item.manual) {
                auto issue = error("Ownership002", "Unreleased allocation",
                                   "manual allocation '" + item.name + "' requires Release");
                issue.related.push_back({"Allocation originated here", item.origin});
                issue.related.insert(issue.related.end(), item.ownershipTrace.begin(), item.ownershipTrace.end());
                issue.suggestion = "Call Release(" + item.name + ") before leaving the owner scope.";
                throw robix::DiagnosticFailure(std::move(issue));
            }
            releaseAllocation(item);
        }
    }

    static bool allocationInitializer(const std::string& word) {
        return word == "PinnedBuffer" || word == "Buffer" || word == "Own" || word == "Allocate" || word == "Move" ||
               word == "Adopt" || word == "Detach" || word == "OwnWith" || word == "AllocateWith" ||
               word == "Arena" || word == "Region" || word == "Pool" || word == "Cache" || word == "Queue" ||
               word == "Share" || word == "CloneShared" || word == "Weak" || word == "LockWeak";
    }

    void trapUnless(const std::string& failed, const std::string& label) {
        const auto id = std::to_string(nextRegister++);
        instructions += "  br i1 " + failed + ", label %" + label + "Fail" + id +
                        ", label %" + label + "Okay" + id + "\n" + label + "Fail" + id + ":\n";
        runtimeFailure(label);
        declareCleanupRuntime();
        instructions.append(robix::ir::Unwind{});
        abortExecution(5);
        instructions += label + "Okay" + id + ":\n";
    }

    void abortExecution(int status) {
        if (freestanding) {
            terminationUsed = true;
            instructions += "  call void @robix.terminate(i32 " + std::to_string(status) + ")\n";
        } else {
            if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
            instructions += "  call void @llvm.trap()\n";
        }
        instructions += "  unreachable\n";
    }

    bool traceDeclared = false;

    void declareTrace() {
        if (traceDeclared) return;
        traceDeclared = true;
        definitions += "%robix.trace = type { ptr, ptr, ptr, i32, i32 }\n"
                       "@robix.trace.head = internal thread_local global ptr null\n"
                       "declare void @rx_RobixFatal(ptr, ptr, i32, i32, ptr)\n";
    }

    std::string diagnosticConstant(const std::string& text) {
        const auto name = "@.diagnostic." + std::to_string(nextRegister++);
        constexpr char digits[] = "0123456789ABCDEF";
        std::string encoded;
        for (unsigned char ch : text) {
            encoded += '\\';
            encoded += digits[ch >> 4];
            encoded += digits[ch & 15];
        }
        definitions += name + " = private unnamed_addr constant [" +
                       std::to_string(text.size() + 1) + " x i8] c\"" + encoded + "\\00\"\n";
        return name;
    }

    Value stringConstant(const std::string& text, const std::string& type = "Ptr") {
        const auto name = diagnosticConstant(text);
        literalBytes.emplace(name, text);
        return {type, name};
    }

    static bool stringSpelling(const std::string& text) {
        return !text.empty() && (text.front() == '"' || text.rfind("r\"", 0) == 0 || text.rfind("$\"", 0) == 0);
    }

    static std::string decodedLiteral(const std::string& text) {
        const bool multiline = text.rfind("\"\"\"", 0) == 0;
        const bool raw = text.rfind("r\"", 0) == 0;
        const auto closing = text.size() - (multiline ? 3 : 1);
        std::string bytes;
        for (size_t index = multiline ? 3 : raw ? 2 : 1; index < closing;) {
            if (!raw && !multiline && text[index] == '\\') {
                uint32_t scalar;
                if (!robix::literalEscape(text, index, scalar)) throw std::runtime_error("invalid literal escape");
                robix::appendScalar(bytes, scalar);
            } else {
                if (!multiline || text[index] != '\r') bytes += text[index];
                ++index;
            }
        }
        return bytes;
    }

    std::string interpolationText(const Value& item, const std::string& format) const {
        const auto literal = literalBytes.find(item.operand);
        if (format.empty() && literal != literalBytes.end()) return literal->second;
        if (format.empty() && item.type == "Bool" && (item.operand == "0" || item.operand == "1"))
            return item.operand == "1" ? "True" : "False";
        if (format.empty() && item.type == "Char" && item.operand.find_first_not_of("0123456789") == std::string::npos) {
            if (item.operand == "0") throw std::runtime_error("interpolation cannot insert NUL into a string");
            std::string text;
            robix::appendScalar(text, static_cast<uint32_t>(std::stoul(item.operand)));
            return text;
        }
        if (integerWidth(item.type) && !item.operand.empty() && item.operand.find_first_not_of("-0123456789") == std::string::npos) {
            if (format.empty() || format == "d") return item.operand;
            if (format == "x" || format == "X") {
                const bool negative = item.operand.front() == '-';
                std::ostringstream text;
                if (negative) text << '-';
                if (format == "X") text << std::uppercase;
                text << std::hex << std::stoull(negative ? item.operand.substr(1) : item.operand);
                return text.str();
            }
        }
        throw std::runtime_error("interpolation requires static text, Bool, Char or an integer with optional d, x or X format");
    }

    std::string interpolatedText(size_t first, size_t last) {
        const auto savedToken = token;
        const auto savedStart = tokenStart, savedEnd = position;
        std::string bytes;
        for (size_t cursor = first + 2; cursor < last - 1;) {
            if (source.compare(cursor, 2, "${") == 0) {
                position = cursor + 2;
                advance();
                const auto count = instructions.size();
                const auto item = value();
                if (instructions.size() != count || item.freshOwner)
                    throw std::runtime_error("Edition 1 interpolation requires a compile-time expression");
                std::string format;
                if (token == ":") { advance(); format = identifier(); }
                if (token != "}") throw std::runtime_error("expected '}' after interpolation expression");
                bytes += interpolationText(item, format);
                cursor = position;
            } else if (source[cursor] == '\\') {
                uint32_t scalar;
                if (!robix::literalEscape(source, cursor, scalar)) throw std::runtime_error("invalid interpolation escape");
                robix::appendScalar(bytes, scalar);
            } else bytes += source[cursor++];
        }
        token = savedToken;
        tokenStart = savedStart;
        position = savedEnd;
        return bytes;
    }

    void beginTrace(const std::string& function, const robix::SourceSpan& site) {
        if (!runtimeDiagnostics || freestanding) return;
        declareTrace();
        traceFrame = reserveEntry("%robix.trace");
        const auto previous = emit("load ptr, ptr @robix.trace.head");
        const std::vector<std::string> fields{"ptr " + previous, "ptr " + diagnosticConstant(function),
            "ptr " + diagnosticConstant(robix::diagnosticText(robix::displayPath(site.file))), "i32 " + std::to_string(site.line),
            "i32 " + std::to_string(site.column)};
        for (size_t index = 0; index < fields.size(); ++index) {
            const auto field = emit("getelementptr %robix.trace, ptr " + traceFrame + ", i32 0, i32 " + std::to_string(index));
            instructions += "  store " + fields[index] + ", ptr " + field + "\n";
        }
        instructions += "  store ptr " + traceFrame + ", ptr @robix.trace.head\n";
    }

    void endTrace() {
        if (traceFrame.empty()) return;
        const auto previous = emit("load ptr, ptr " + traceFrame);
        instructions += "  store ptr " + previous + ", ptr @robix.trace.head\n";
    }

    void runtimeFailure(const std::string& check, const robix::SourceSpan& site) {
        if (!runtimeDiagnostics || freestanding) return;
        declareTrace();
        const auto head = emit("load ptr, ptr @robix.trace.head");
        instructions += "  call void @rx_RobixFatal(ptr " + diagnosticConstant(check) + ", ptr " +
                        diagnosticConstant(robix::diagnosticText(robix::displayPath(site.file))) + ", i32 " + std::to_string(site.line) +
                        ", i32 " + std::to_string(site.column) + ", ptr " + head + ")\n";
    }

    void runtimeFailure(const std::string& check) { runtimeFailure(check, sourceSpan()); }

    void declareMemoryService(const std::string& name, const std::string& result,
                              const std::string& parameters) {
        if (freestanding) throw std::runtime_error("hosted memory service in freestanding profile");
        if (allocatorMode == "None" || allocatorMode == "External")
            throw std::runtime_error("allocator policy forbids hosted memory services");
        if (memoryServices.insert(name).second)
            definitions += "declare " + result + " " + name + "(" + parameters + ")\n";
    }

    Allocation& handle(const std::string& name, const std::string& kind) {
        auto* item = allocation(name);
        if (!item || item->address.empty() || item->kind != kind)
            throw std::runtime_error("expected a live " + kind + " binding: '" + name + "'");
        return *item;
    }

    bool initializeMemoryService(const std::string& operation, const std::string& name) {
        std::string target, argument, release, kind;
        if (operation == "Arena" || operation == "Region" || operation == "Pool" ||
            operation == "Cache" || operation == "Queue") {
            const auto capacity = typedValue("Int32").operand;
            target = "@rx_mem_group";
            declareMemoryService(target, "ptr", "i32, i32");
            argument = "i32 " + capacity + ", i32 " + (operation == "Pool" ? "1" : operation == "Cache" ? "2" : operation == "Queue" ? "3" : "0");
            release = "@rx_mem_drop_group";
            kind = operation == "Queue" ? "queue" : "group";
        } else if (operation == "Share") {
            argument = "i32 " + typedValue("Int32").operand;
            target = "@rx_mem_share";
            declareMemoryService(target, "ptr", "i32");
            release = "@rx_mem_drop_shared";
            kind = "shared";
        } else if (operation == "CloneShared" || operation == "Weak" || operation == "LockWeak") {
            const auto source = identifier();
            const auto& item = handle(source, operation == "LockWeak" ? "weak" : "shared");
            argument = "ptr " + item.address;
            target = operation == "Weak" ? "@rx_mem_weak" : "@rx_mem_lock";
            declareMemoryService(target, "ptr", "ptr");
            release = operation == "Weak" ? "@rx_mem_drop_weak" : "@rx_mem_drop_shared";
            kind = operation == "Weak" ? "weak" : "shared";
        } else return false;
        expect(")");
        declareMemoryService(release, "void", "ptr");
        if (operation == "Arena" || operation == "Region" || operation == "Pool" || operation == "Share" ||
            operation == "Cache" || operation == "Queue")
            instructions += "  ; robix.heap.allocate\n";
        const auto address = emit("call ptr " + target + "(" + argument + ")");
        trapUnless(emit("icmp eq ptr " + address + ", null"), "handle");
        trackAllocation({name, address, false, {}, release, kind});
        return true;
    }

    std::string newCell(const Value& initial) {
        if (freestanding) throw std::runtime_error("hosted allocation in freestanding profile");
        if (allocatorMode == "None" || allocatorMode == "External")
            throw std::runtime_error("allocator policy forbids system allocation");
        const auto size = irType("USize");
        if (!allocatorDeclared) {
            definitions += "declare ptr @malloc(" + size + ")\ndeclare void @free(ptr)\n";
            allocatorDeclared = true;
        }
        instructions += "  ; robix.heap.allocate\n";
        const auto address = emit("call ptr @malloc(" + size + " 4)");
        trapUnless(emit("icmp eq ptr " + address + ", null"), "field");
        storeValue(initial, address, 1);
        return address;
    }

    void initializeAllocation(const std::string& name) {
        const auto operation = token;
        advance();
        expect("(");
        if (operation == "PinnedBuffer") {
            requireHardware(operation);
            const auto count = typedValue("Int32");
            expect(")");
            const auto invalid = emit("icmp ule i32 " + count.operand + ", 0");
            const auto high = emit("icmp ugt i32 " + count.operand + ", " +
                std::to_string(std::min<uint64_t>(INT32_MAX, SIZE_MAX / 4)));
            trapUnless(emit("or i1 " + invalid + ", " + high), "pinnedSize");
            const auto layout = irType("USize");
            const auto size = layout == "i32" ? count.operand : emit("zext i32 " + count.operand + " to " + layout);
            const auto bytes = emit("mul " + layout + " " + size + ", 4");
            declareMemoryService("@rx_mem_pin", "ptr", layout);
            declareMemoryService("@rx_mem_unpin", "void", "ptr");
            instructions += "  ; robix.heap.allocate\n";
            const auto address = emit("call ptr @rx_mem_pin(" + layout + " " + bytes + ")");
            trapUnless(emit("icmp eq ptr " + address + ", null"), "pin");
            trackAllocation({name, address, false, {}, "@rx_mem_unpin", "pinned", {}, 0, count.operand, bytes});
            return;
        }
        if (operation == "Buffer") {
            const auto size = typedValue("Int32");
            uint64_t alignment = 0;
            if (token == ",") {
                advance();
                alignment = positiveBudget();
                if (alignment > 4096 || (alignment & (alignment - 1)))
                    throw std::runtime_error("buffer alignment must be a power of two up to 4096");
            }
            expect(")");
            if (size.operand.empty() || size.operand.find_first_not_of("-0123456789") != std::string::npos)
                throw std::runtime_error("Buffer capacity must be a compile-time Int32");
            const auto capacity = std::stoll(size.operand);
            if (capacity <= 0 || capacity > INT32_MAX)
                throw std::runtime_error("Buffer capacity must be positive");
            const auto layout = "[" + std::to_string(capacity) + " x i32]";
            const auto address = reserveEntry(layout, alignment);
            instructions += "  store " + layout + " zeroinitializer, ptr " + address + "\n";
            trackAllocation({name, address, false, {}, "", "buffer", {}, static_cast<int32_t>(capacity)});
            return;
        }
        if (initializeMemoryService(operation, name)) return;
        if (operation == "Own" || operation == "Allocate" ||
            operation == "OwnWith" || operation == "AllocateWith") {
            const bool custom = operation == "OwnWith" || operation == "AllocateWith";
            const bool manual = operation == "Allocate" || operation == "AllocateWith";
            const auto size = irType("USize");
            std::string allocate = "@malloc", release = "@free";
            if (custom) {
                if (!packageScope.empty()) throw std::runtime_error("managed packages cannot invoke native allocators");
                const auto allocator = identifier();
                if (!allocators.count(allocator)) throw std::runtime_error("unknown allocator '" + allocator + "'");
                allocate = "@" + symbol(allocators.at(allocator).first);
                release = "@" + symbol(allocators.at(allocator).second);
                expect(",");
            } else {
                if (freestanding) throw std::runtime_error("hosted allocation in freestanding profile");
                if (allocatorMode == "None" || allocatorMode == "External")
                    throw std::runtime_error("allocator policy forbids system allocation");
                if (!allocatorDeclared) {
                    definitions += "declare ptr @malloc(" + size + ")\ndeclare void @free(ptr)\n";
                    allocatorDeclared = true;
                }
            }
            const auto initial = typedValue("Int32");
            expect(")");
            instructions += "  ; robix.heap.allocate\n";
            const auto address = emit("call ptr " + allocate + "(" + size + " 4)");
            trapUnless(emit("icmp eq ptr " + address + ", null"), "allocation");
            storeValue(initial, address, 1);
            trackAllocation({name, address, manual, {}, release});
            return;
        }
        const auto transferSite = sourceSpan();
        const auto original = identifier();
        auto* candidate = allocation(original);
        if (operation == "Move" && candidate && !candidate->address.empty() &&
            !candidate->destructorCall.empty() && locals.count(original)) {
            requireCurrentScope(*candidate);
            checkBorrow(original, true);
            expect(")");
            const auto object = locals.at(original);
            auto moved = *candidate;
            unregisterCleanup(*candidate);
            candidate->address.clear();
            candidate->ownershipTrace.push_back({"Object ownership transferred to " + name, transferSite});
            locals.erase(original);
            moved.name = name;
            moved.ownershipTrace.push_back({"Object ownership received from " + original, transferSite});
            trackAllocation(std::move(moved), object.type);
            locals.emplace(name, object);
            return;
        }
        auto& from = liveAllocation(original);
        requireCurrentScope(from);
        expect(")");
        if ((operation == "Adopt" && !from.manual) || (operation == "Detach" && from.manual))
            throw std::runtime_error(operation + " requires the opposite ownership strategy");
        const bool manual = operation == "Detach" || (operation == "Move" && from.manual);
        unregisterCleanup(from);
        Allocation moved = from;
        from.address.clear();
        from.ownershipTrace.push_back({"Ownership transferred to " + name, transferSite});
        moved.ownershipTrace.push_back({"Ownership received from " + from.name, transferSite});
        moved.name = name;
        moved.manual = manual;
        trackAllocation(std::move(moved));
    }

    enum class Access { Public, Internal, Protected, Private };

    struct Field {
        std::string name;
        std::string type;
        bool hidden = false;
        std::string ownership;
        bool padding = false;
        bool writable = false;
        Access access = Access::Public;
        std::string owner;
    };
    struct Method {
        std::string result;
        std::string owner;
        bool property = false;
        bool shared = false;
        bool hidden = false;
        bool abstract = false;
        bool virtualMethod = false;
        Signature signature;
        bool sealedMethod = false;
        std::string setterField;
        bool setterPrivate = false;
        Access access = Access::Public;
        Access setterAccess = Access::Public;
    };
    struct MemberConstant { Value value; Access access; };
    struct Class {
        std::vector<Field> fields;
        std::map<std::string, Method> methods;
        std::map<std::string, MemberConstant> constants;
        std::set<std::string> contracts;
        std::string base;
        bool abstract = false;
        bool sealed = false;
        bool structure = false;
        bool packed = false;
        bool destructor = false;
        std::vector<Signature> constructors;
    };
    struct TypeTemplate {
        std::vector<std::string> parameters;
        std::string declaration;
        std::string file;
        std::string scope, package, legacy;
        bool contract;
        std::vector<std::set<std::string>> requirements;
        std::vector<std::string> defaults;
    };
    std::map<std::string, TypeTemplate> typeTemplates;
    std::map<std::string, std::string> typeBindings;
    std::map<std::string, std::string> typeAliases;
    std::map<std::string, std::pair<std::string, uint64_t>> arrayTypes;
    std::set<std::string> optionalLayouts;
    size_t typeDepth = 0;
    std::set<std::string> instantiating;
    std::string memberOwner;
    const Class* buildingClass = nullptr;
    bool objectCounterDeclared = false;
    bool textOperationsDeclared = false;
    bool callableDeclared = false;
    std::set<std::string> callableAdapters;
    std::map<std::string, Class> classes;
    std::map<std::string, std::map<std::string, int32_t>> enums;
    struct InterfaceMember {
        Signature signature;
        bool property = false;
    };
    std::map<std::string, std::map<std::string, InterfaceMember>> interfaces;
    std::map<std::string, std::set<std::string>> interfaceParents;
    std::string definitions;
    robix::ir::Body instructions;
    std::string entryStorage;
    unsigned nextRegister = 0;
    std::set<std::string> llvmIntrinsics;

    std::string emit(const std::string& instruction) {
        const auto reg = "%v" + std::to_string(nextRegister++);
        instructions += "  " + reg + " = " + instruction + "\n";
        return reg;
    }

    Value loadValue(const std::string& type, const std::string& address, uint64_t alignment = 0,
                    robix::ir::Access access = robix::ir::Access::Ordinary) {
        const auto result = "%v" + std::to_string(nextRegister++);
        instructions.append(robix::ir::Load{result, {type, irType(type)}, address, alignment, access});
        return {type, result};
    }

    void storeValue(const Value& value, const std::string& address, uint64_t alignment = 0,
                    robix::ir::Access access = robix::ir::Access::Ordinary) {
        instructions.append(robix::ir::Store{{value.type, irType(value.type)}, value.operand,
                                             address, alignment, access});
    }

    std::string irType(const std::string& name) {
        if (!name.empty() && name.front() == '[') return name;
        if (nullableType(name)) {
            const auto element = name.substr(0, name.size() - 1);
            if (nullableAddress(element)) return "ptr";
            const auto layout = "%optional." + element;
            if (optionalLayouts.insert(layout).second)
                definitions += layout + " = type { i1, " + irType(element) + " }\n";
            return layout;
        }
        if (name == "$ArgumentPack") return "{ ptr, i32 }";
        if (name == "$OwnedCell") return "ptr";
        if (const auto array = arrayTypes.find(name); array != arrayTypes.end())
            return "[" + std::to_string(array->second.second) + " x " + irType(array->second.first) + "]";
        if (exitCodeType(name)) return "ptr";
        if (const char *primitive = rx_kernel_type(name.c_str())) return primitive;
        if (enums.count(name)) return "i32";
        if (interfaces.count(name)) return "%interface." + name;
        if (name.rfind("$Ticket:", 0) == 0) return "i32";
        if (name == "Ptr?" || (name.rfind("$Ref:", 0) == 0 || name.rfind("$MutRef:", 0) == 0)) return "ptr";
        if (name == "$Unary") return "%callable";
        if (name == "$T") return "ptr";
        return "%class." + name;
    }

    void declareLetRuntime() {
        if (letRuntime) return;
        letRuntime = true;
        definitions += R"(%robix.let = type { i32, ptr, ptr }

define internal void @robix.cleanup.let.drop(ptr %binding) {
entry:
  %action = getelementptr %robix.let, ptr %binding, i32 0, i32 2
  %drop = load ptr, ptr %action
  %empty = icmp eq ptr %drop, null
  br i1 %empty, label %done, label %release
release:
  store ptr null, ptr %action
  %storage = getelementptr %robix.let, ptr %binding, i32 0, i32 1
  %payload = load ptr, ptr %storage
  call void %drop(ptr %payload)
  br label %done
done:
  ret void
}
)";
    }

    static bool isLet(const Value& value) { return value.type == "$Let"; }

    bool ownsStorage(const std::string& type) const {
        const auto found = classes.find(type);
        return found != classes.end() && found->second.destructor;
    }

    std::string letTag(const std::string& type) {
        return std::to_string(letTags.emplace(type, static_cast<unsigned>(letTags.size()) + 1).first->second);
    }

    std::string letField(const std::string& slot, unsigned index) {
        return emit("getelementptr %robix.let, ptr " + slot + ", i32 0, i32 " + std::to_string(index));
    }

    std::string letTypeTest(const Value& binding, const std::string& type, const std::string& comparison) {
        const auto actual = emit("load i32, ptr " + binding.operand);
        return emit("icmp " + comparison + " i32 " + actual + ", " + letTag(type));
    }

    std::vector<std::string> payloadFields(const std::string& type) const {
        if (type == "$Unary") return {"Ptr", "Int32"};
        if (interfaces.count(type)) return std::vector<std::string>(interfaces.at(type).size() + 1, "Ptr");
        if (!classes.count(type)) return {};
        const auto& object = classes.at(type);
        std::vector<std::string> fields;
        for (const auto& field : object.fields)
            fields.push_back(field.padding ? "" : field.type);
        if (!object.structure) fields.push_back("UInt64");
        return fields;
    }

    std::string payloadField(const std::string& type, const std::string& payload, size_t index) {
        return emit("getelementptr " + irType(type) + ", ptr " + payload + ", i32 0, i32 " + std::to_string(index));
    }

    // The LLVM interpreter accesses dynamic aggregate storage field by field.
    Value loadPayload(const std::string& type, const std::string& payload) {
        const auto fields = payloadFields(type);
        if (fields.empty() && !classes.count(type)) return loadValue(type, payload, 1);
        std::string aggregate = "undef";
        for (size_t index = 0; index < fields.size(); ++index) {
            if (fields[index].empty()) continue;
            const auto value = loadPayload(fields[index], payloadField(type, payload, index));
            aggregate = emit("insertvalue " + irType(type) + " " + aggregate + ", " + irType(value.type) +
                             " " + value.operand + ", " + std::to_string(index));
        }
        return {type, aggregate};
    }

    void storePayload(const Value& value, const std::string& payload) {
        const auto fields = payloadFields(value.type);
        if (fields.empty() && !classes.count(value.type)) {
            storeValue(value, payload, 1);
            return;
        }
        for (size_t index = 0; index < fields.size(); ++index) {
            if (fields[index].empty()) continue;
            const auto operand = emit("extractvalue " + irType(value.type) + " " + value.operand +
                                      ", " + std::to_string(index));
            storePayload({fields[index], operand}, payloadField(value.type, payload, index));
        }
    }

    Value concreteValue(Value binding, const std::string& expected = {}, bool explicitCast = false,
                        bool ownerAccess = false) {
        if (!isLet(binding)) return binding;
        const auto type = explicitCast || binding.currentType.empty() ? expected : binding.currentType;
        if (type.empty() || type == "$T" || type == "Void" || type == "$Let") {
            auto issue = error("Let001", "Dynamic type required", "the current Let type is selected at runtime");
            issue.suggestion = "Use IsType(value, Type) to test the type or AsType(value, Type) to read it.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (ownsStorage(type) && !ownerAccess)
            throw robix::DiagnosticFailure(error("Let002", "Dynamic owner cannot be copied",
                                                "access members through the owning Let binding"));
        trapUnless(letTypeTest(binding, type, "ne"), "dynamicType");
        const auto payload = emit("load ptr, ptr " + letField(binding.operand, 1));
        return loadPayload(type, payload);
    }

    void assignLet(Value& binding, const Value& value, bool initialize) {
        const auto& slot = binding.operand;
        auto& storage = letStorage.at(slot);
        if (isLet(value)) {
            if (slot == value.operand) return;
            if (ownsStorage(value.currentType))
                throw robix::DiagnosticFailure(error("Let002", "Dynamic owner cannot be copied",
                                                    "a fresh owning value is required"));
            const auto action = emit("load ptr, ptr " + letField(value.operand, 2));
            trapUnless(emit("icmp ne ptr " + action + ", null"), "dynamicOwnership");
            const auto tag = emit("load i32, ptr " + value.operand);
            const auto payload = emit("load ptr, ptr " + letField(value.operand, 1));
            if (!initialize) instructions += "  call void @robix.cleanup.let.drop(ptr " + slot + ")\n";
            instructions += "  call void @robix.cleanup.let.copy(i32 " + tag + ", ptr " + storage.payload + ", ptr " + payload + ")\n";
            instructions += "  store i32 " + tag + ", ptr " + slot + "\n";
            storage.sources.insert(value.operand);
            letCopies = true;
        } else {
            if (!value.borrowedFrom.empty() || value.type == "$T" || value.type == "Void" ||
                (ownsStorage(value.type) && !value.freshOwner))
                throw robix::DiagnosticFailure(error("Let003", "Invalid dynamic value",
                                                    "Let requires a concrete value and preserves borrow and ownership rules"));
            const bool owning = ownsStorage(value.type);
            const auto destructor = owning ? "@robix.cleanup.let.destroy." + letTag(value.type) : "null";
            if (owning) letOwners.insert(value.type);
            if (!initialize) {
                if (owning) {
                    // Keep the replacement owned while the previous value's destructor runs.
                    const auto temporary = reserveEntry(irType(value.type));
                    storePayload(value, temporary);
                    trackAllocation({{}, temporary, false, {}, destructor, "let"});
                }
                instructions += "  call void @robix.cleanup.let.drop(ptr " + slot + ")\n";
            }
            storePayload(value, storage.payload);
            instructions += "  store ptr " + destructor + ", ptr " + letField(slot, 2) + "\n";
            instructions += "  store i32 " + letTag(value.type) + ", ptr " + slot + "\n";
            if (owning) {
                instructions += "  ; robix.let.cleanup " + value.type + ".$destructor\n";
                if (!initialize) {
                    unregisterCleanup(allocations.back());
                    allocations.pop_back();
                }
            }
            storage.types.insert(value.type);
        }
        binding.currentType = isLet(value) ? value.currentType : value.type;
    }

    void defineLet(const std::string& name, const Value& value) {
        declareLetRuntime();
        const auto layout = "%robix.let.payload." + std::to_string(nextRegister++);
        const auto payload = reserveEntry(layout);
        const auto slot = reserveEntry("%robix.let");
        letStorage.emplace(slot, LetStorage{layout, payload, {}, {}});
        instructions += "  store ptr " + payload + ", ptr " + letField(slot, 1) + "\n";
        instructions += "  store ptr null, ptr " + letField(slot, 2) + "\n";
        Value binding{"$Let", slot};
        assignLet(binding, value, true);
        trackAllocation({name, slot, false, "call void @robix.cleanup.let.drop(ptr " + slot + ")",
                         "@robix.cleanup.let.drop", "let"});
        locals.emplace(name, std::move(binding));
    }

    void emitLetLayouts() {
        if (!letRuntime) return;
        // A copy can carry any type assigned to its source, including on a loop back edge.
        for (bool changed = true; changed;) {
            changed = false;
            for (auto& [slot, destination] : letStorage) {
                const auto count = destination.types.size();
                for (const auto& source : destination.sources) {
                    const auto& types = letStorage.at(source).types;
                    destination.types.insert(types.begin(), types.end());
                }
                changed |= count != destination.types.size();
            }
        }
        std::string layouts;
        for (const auto& [slot, storage] : letStorage) {
            layouts += storage.layout + " = type { ";
            std::string separator;
            for (const auto& type : storage.types) {
                layouts += separator + irType(type);
                separator = ", ";
            }
            layouts += " }\n";
        }
        definitions.insert(0, layouts);
        auto previous = std::move(instructions);
        instructions.clear();
        if (letCopies) {
            definitions += "define internal void @robix.cleanup.let.copy(i32 %tag, ptr %target, ptr %source) {\n"
                           "entry:\n  switch i32 %tag, label %invalid [\n";
            for (const auto& [type, tag] : letTags) {
                if (ownsStorage(type)) continue;
                const auto suffix = std::to_string(tag);
                definitions += "    i32 " + suffix + ", label %type" + suffix + "\n";
                instructions += "type" + suffix + ":\n";
                storePayload(loadPayload(type, "%source"), "%target");
                instructions += "  ret void\n";
            }
            definitions += "  ]\ninvalid:\n  unreachable\n" + instructions.lower() + "}\n";
            instructions.clear();
        }
        for (const auto& type : letOwners) {
            const auto value = loadPayload(type, "%payload");
            definitions += "define internal void @robix.cleanup.let.destroy." + letTag(type) + "(ptr %payload) {\n" +
                           instructions.lower() + "  call void @" + type + ".$destructor(" + irType(type) + " " +
                           value.operand + ")\n  ret void\n}\n";
            instructions.clear();
        }
        instructions = std::move(previous);
    }

    static void forgetLetTypes(std::map<std::string, Value>& bindings) {
        for (auto& [name, binding] : bindings)
            if (isLet(binding)) binding.currentType.clear();
    }

    void mergeLetTypes(std::map<std::string, Value>& outer, bool conditional) const {
        for (auto& [name, previous] : outer) {
            if (!isLet(previous)) continue;
            const auto& current = locals.at(name).currentType;
            if (!conditional) previous.currentType = current;
            else if (previous.currentType != current) previous.currentType.clear();
        }
    }

    robix::SourceSpan sourceSpan() const {
        return robix::SourceSpan::at(sourcePath, source, tokenStart, position,
                                     sourceLineOffset, sourceColumnOffset);
    }

    void report(const robix::Diagnostic& issue) const {
        if (diagnosticRecords) issue.record(std::cerr);
        else issue.print(std::cerr);
    }

    robix::Diagnostic error(const std::string& code, const std::string& title, const std::string& message) const {
        robix::Diagnostic issue{robix::Severity::Error, {}, code, message, title};
        issue.span = sourceSpan();
        return issue;
    }

    bool contextual(const std::string& spelling) const {
        return rx_equal_fold(token.c_str(), spelling.c_str());
    }

    void contextualKeyword(const std::string& spelling) {
        if (!contextual(spelling)) { expect(spelling); return; }
        if (token != spelling) {
            auto issue = error("03.01", "Keyword spelling", "keyword '" + token + "' should be '" + spelling + "'");
            issue.severity = robix::Severity::Warning;
            issue.expected = spelling;
            issue.actual = token;
            issue.suggestion = "Use '" + spelling + "' in this keyword position.";
            report(issue);
        }
        advance();
    }

    static const std::map<std::string, unsigned>& modifierOrder() {
        static const std::map<std::string, unsigned> rules{
            {"Public", 1}, {"Private", 1}, {"Protected", 1}, {"Internal", 1},
            {"Static", 2}, {"Mut", 3}, {"Sealed", 3}, {"Abstract", 4}, {"Virtual", 4}, {"Override", 4}
        };
        return rules;
    }

    struct Modifiers {
        Access access = Access::Public;
        std::set<std::string> words;
    };

    Modifiers readModifiers() {
        Modifiers result;
        unsigned previous = 0;
        for (;;) {
            const auto& rules = modifierOrder();
            const auto word = std::find_if(rules.begin(), rules.end(), [&](const auto& rule) { return contextual(rule.first); });
            if (word == rules.end()) return result;
            const auto& [name, rank] = *word;
            if (!result.words.insert(name).second)
                throw robix::DiagnosticFailure(error("Modifier001", "Duplicate modifier", name));
            if (rank == previous)
                throw robix::DiagnosticFailure(error("Modifier002", "Conflicting modifiers", name));
            if (rank < previous)
                throw robix::DiagnosticFailure(error("Modifier003", "Modifier out of order",
                    "place visibility before Static, then Mut or Sealed, then Abstract, Virtual, or Override"));
            previous = rank;
            if (name == "Private") result.access = Access::Private;
            if (name == "Protected") result.access = Access::Protected;
            if (name == "Internal") result.access = Access::Internal;
            contextualKeyword(name);
        }
    }

    std::string syntaxKey(const std::string& spelling) const {
        const auto owner = activePackage.empty() ? legacyPackage : activePackage;
        const auto own = activePackage.empty() ? spelling : owner + "." + spelling;
        const auto registered = extensionOwners.find(own);
        if (registered != extensionOwners.end() && registered->second == owner) return own;
        const auto& enabled = importScope().syntax;
        const auto found = enabled.find(spelling);
        return found == enabled.end() ? std::string{} : found->second;
    }

    template<class Parse>
    auto expandSyntax(const std::string& key, const std::string& canonical, Parse parse) {
        if (++syntaxExpansions > 4096 || syntaxDepth >= 64)
            throw robix::DiagnosticFailure(error("Syntax004", "Package syntax limit", "syntax expansion budget exhausted"));
        struct Expansion {
            size_t& depth;
            explicit Expansion(size_t& active) : depth(active) { ++depth; }
            ~Expansion() { --depth; }
        } expansion(syntaxDepth);
        const auto site = sourceSpan();
        const auto spelling = token;
        token = canonical;
        try {
            return parse();
        } catch (robix::DiagnosticFailure& failure) {
            failure.detail.related.push_back({"Expanded package syntax " + spelling, site});
            if (syntaxOrigins.count(key))
                failure.detail.related.push_back({"Package syntax declared here", syntaxOrigins.at(key)});
            throw;
        } catch (const std::runtime_error& error) {
            auto issue = this->error("Syntax002", "Package syntax expansion", error.what());
            issue.related.push_back({"Expanded package syntax " + spelling, site});
            if (syntaxOrigins.count(key))
                issue.related.push_back({"Package syntax declared here", syntaxOrigins.at(key)});
            throw robix::DiagnosticFailure(std::move(issue));
        }
    }

    void advance() {
        if (++tokensRead > 500000)
            throw robix::DiagnosticFailure(error("Syntax004", "Compiler token limit", "compile-time token budget exhausted"));
        robix::Lexeme next = robix::lex(source, position);
        while (next.trivia()) next = robix::lex(source, next.end);
        tokenStart = next.start;
        position = next.end;
        if (next.kind == robix::TokenKind::Invalid)
            throw robix::DiagnosticFailure(error(next.code, next.title, next.message));
        token = source.substr(next.start, next.end - next.start);
    }

    void expect(const std::string& expected) {
        if (expected == ">" && token == ">=") {
            token = "=";
            ++tokenStart;
            return;
        }
        if (token != expected) {
            if (rx_staged_word(token.c_str()))
                throw robix::DiagnosticFailure(error("Keyword001", "Staged keyword",
                    token + " is reserved until its grammar and semantics are enabled"));
            const auto actual = token.empty() ? "end of input" :
                (stringSpelling(token) || token.front() == 39) ? "literal" : token;
            auto issue = error("Syntax001", "Unexpected token", "expected '" + expected + "', found '" + actual + "'");
            issue.expected = expected;
            issue.actual = actual;
            if (expected == ";" || expected == ")" || expected == "}")
                issue.suggestion = "Insert '" + expected + "' before " + actual + ".";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        advance();
    }

    std::string specialize(const std::string& name) {
        const auto& generic = typeTemplates.at(name);
        expect("<");
        std::vector<std::string> arguments;
        for (size_t index = 0; index < generic.parameters.size(); ++index) {
            if (token == ">" || token == ">=") {
                if (generic.defaults[index].empty())
                    throw robix::DiagnosticFailure(error("Generic001", "Missing generic argument", generic.parameters[index]));
                arguments.push_back(generic.defaults[index]);
            } else {
                if (index) expect(",");
                arguments.push_back(type());
            }
            if (arguments.back() == "$T") throw std::runtime_error("generic type needs a concrete argument");
            validateGeneric(generic.requirements[index], arguments.back());
        }
        expect(">");
        std::string instance = name;
        for (const auto& argument : arguments) {
            const auto spelling = nullableType(argument) ? argument.substr(0, argument.size() - 1) + "$0" : argument;
            instance += "$" + (arguments.size() > 1 ? std::to_string(spelling.size()) + "$" : "") + spelling;
        }
        if (classes.count(instance) || interfaces.count(instance)) return instance;
        if (!instantiating.insert(instance).second)
            throw std::runtime_error("recursive generic layout '" + instance + "'");

        auto savedSource = std::move(source);
        auto savedPath = std::move(sourcePath);
        auto savedPackageScope = packageScope;
        auto savedPackage = std::exchange(activePackage, generic.package);
        auto savedLegacy = std::exchange(legacyPackage, generic.legacy);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        auto savedBindings = typeBindings;
        auto savedLocals = std::move(locals);
        auto savedSlots = std::move(mutableSlots);
        auto savedInstructions = std::move(instructions);
        auto savedEntry = std::move(entryStorage);
        entryStorage.clear();
        instructions.clear(); locals.clear(); mutableSlots.clear();
        auto savedAllocations = std::move(allocations);
        allocations.clear();
        const auto savedScope = allocationScope;
        allocationScope = 0;
        auto savedOwner = std::move(memberOwner);
        auto savedParameter = std::move(parameterType);
        auto savedTrace = std::move(traceFrame);
        traceFrame.clear();
        auto savedThrows = std::move(functionThrows);
        functionThrows.clear();
        auto savedHandlers = std::move(catchTargets);
        catchTargets.clear();
        auto savedLoops = std::exchange(loopTargets, {});
        parameterType.clear();
        source = generic.declaration;
        sourcePath = generic.file;
        packageScope = generic.scope;
        position = 0;
        typeBindings.clear();
        for (size_t index = 0; index < arguments.size(); ++index)
            typeBindings.emplace(generic.parameters[index], arguments[index]);
        advance();
        if (generic.contract) interfaceDeclaration(instance);
        else classDeclaration(instance);
        instantiating.erase(instance);

        source = std::move(savedSource);
        sourcePath = std::move(savedPath);
        packageScope = std::move(savedPackageScope);
        activePackage = std::move(savedPackage);
        legacyPackage = std::move(savedLegacy);
        token = std::move(savedToken);
        position = savedPosition; tokenStart = savedStart;
        typeBindings = std::move(savedBindings);
        locals = std::move(savedLocals);
        mutableSlots = std::move(savedSlots);
        instructions = std::move(savedInstructions);
        entryStorage = std::move(savedEntry);
        allocations = std::move(savedAllocations);
        allocationScope = savedScope;
        memberOwner = std::move(savedOwner);
        parameterType = std::move(savedParameter);
        traceFrame = std::move(savedTrace);
        functionThrows = std::move(savedThrows);
        catchTargets = std::move(savedHandlers);
        loopTargets = std::move(savedLoops);
        return instance;
    }

    void rememberTemplate(const std::string& name, size_t start, size_t headerEnd, bool contract) {
        expect("<");
        std::vector<std::string> parameters;
        std::vector<std::set<std::string>> requirements;
        std::vector<std::string> defaults;
        for (;;) {
            const auto parameter = identifier();
            if (unavailable(parameter) || parameter == name ||
                std::find(parameters.begin(), parameters.end(), parameter) != parameters.end())
                throw std::runtime_error("invalid generic type parameter");
            parameters.push_back(parameter);
            requirements.emplace_back();
            if (token == ":") { advance(); readGenericConstraints(requirements.back()); }
            if (token == "=") {
                advance();
                defaults.push_back(type());
            } else {
                if (!defaults.empty() && !defaults.back().empty())
                    throw robix::DiagnosticFailure(error("Generic001", "Required type parameter after a default", parameter));
                defaults.emplace_back();
            }
            if (token != ",") break;
            advance();
        }
        expect(">");
        readWhere(parameters, requirements);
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
                auto parameterText = source.substr(headerEnd, bodyStart-headerEnd);
                for (char& byte : parameterText) if (byte != '\n') byte = ' ';
                typeTemplates.emplace(name, TypeTemplate{parameters,
                    prefix + source.substr(start, headerEnd-start) + parameterText +
                    source.substr(bodyStart,end-bodyStart), sourcePath, packageScope, activePackage, legacyPackage,
                    contract, std::move(requirements), std::move(defaults)});
            }
        }
    }

    void readGenericConstraints(std::set<std::string>& constraints) {
        for (;;) {
            auto name = token;
            if (name == "Integer" || name == "Copyable" || name == "Class" || name == "Struct") advance();
            else {
                name = type(false, true);
                if (!interfaces.count(name))
                    throw robix::DiagnosticFailure(error("Generic001", "Invalid generic constraint", name));
            }
            if (!constraints.insert(name).second)
                throw robix::DiagnosticFailure(error("Generic001", "Duplicate generic constraint", name));
            if (token != "&") break;
            advance();
        }
    }

    void readWhere(const std::vector<std::string>& names, std::vector<std::set<std::string>>& constraints) {
        if (token != "Where") return;
        advance();
        for (;;) {
            const auto parameter = identifier();
            const auto found = std::find(names.begin(), names.end(), parameter);
            if (found == names.end())
                throw robix::DiagnosticFailure(error("Generic001", "Unknown type parameter in Where", parameter));
            expect(":");
            readGenericConstraints(constraints[static_cast<size_t>(std::distance(names.begin(), found))]);
            if (token != ",") break;
            advance();
        }
    }

    void validateGeneric(const std::set<std::string>& constraints, const std::string& argument) {
        for (const auto& constraint : constraints) {
            if (argument == "$T" && functionConstraints.count(activeFunction) &&
                functionConstraints.at(activeFunction).count(constraint)) continue;
            const auto cls = classes.find(argument);
            const bool satisfies = constraint == "Integer" ? integerWidth(argument) != 0 :
                constraint == "Copyable" ? cls == classes.end() || !cls->second.destructor :
                constraint == "Class" ? cls != classes.end() && !cls->second.structure :
                constraint == "Struct" ? cls != classes.end() && cls->second.structure :
                cls != classes.end() && cls->second.contracts.count(constraint);
            if (!satisfies)
                throw robix::DiagnosticFailure(error("Generic001", "Invalid generic argument",
                    argument + " does not satisfy " + constraint + (constraint == "Integer" ? " (requires an Integer type argument)" : "")));
        }
    }

    std::string resolveTypeAlias(std::string name) const {
        if (name == "Int") return "Int32";
        if (name == "UInt") return "UInt32";
        const auto alias = typeAliases.find(name);
        return alias == typeAliases.end() ? name : alias->second;
    }

    std::string arrayType() {
        expect("<");
        const auto element = type();
        if (!constantScalar(element) && element != "Ptr" && element != "Ptr?" && !enums.count(element))
            throw robix::DiagnosticFailure(error("Type004", "Invalid array element type", "Array requires a scalar element type"));
        expect(",");
        if (robix::lex(token, 0).kind != robix::TokenKind::IntegerLiteral)
            throw robix::DiagnosticFailure(error("Type004", "Invalid array length", "expected an integer literal from 1 to 1024"));
        const auto count = std::stoull(parsedLiteral("UInt64", token, false, tokenStart, position).operand);
        if (count == 0 || count > 1024)
            throw robix::DiagnosticFailure(error("Type004", "Invalid array length", "expected an integer literal from 1 to 1024"));
        advance();
        expect(">");
        const auto name = "$Array$" + std::to_string(count) + "$" + (element == "Ptr?" ? "Ptr$0" : element);
        arrayTypes.emplace(name, std::make_pair(element, count));
        return name;
    }

    std::string type(bool allowVoid = false, bool allowInterface = false, bool allowOwner = false,
                     bool allowBorrow = false, bool allowNever = false) {
        const auto first = tokenStart, last = position;
        if (typeDepth >= 64)
            throw robix::DiagnosticFailure(error("Type004", "Type expression nesting limit", "type expressions exceed 64 levels"));
        struct TypeDepth {
            size_t& depth;
            explicit TypeDepth(size_t& value) : depth(value) { ++depth; }
            ~TypeDepth() { --depth; }
        } nesting(typeDepth);
        auto name = token;
        advance();
        if (name == "(") {
            name = type(allowVoid, allowInterface, allowOwner, allowBorrow, allowNever);
            expect(")");
        } else if (name == "Function") {
            expect("(");
            const auto parameter = type();
            expect(")"); expect(":");
            if (type() != "Int32" || parameter != "Int32")
                throw robix::DiagnosticFailure(error("Type004", "Invalid function type", "expected Function(Int32): Int32"));
            declareCallable();
            name = "$Unary";
        } else if (name == "Ref" || name == "MutRef") {
            if (!allowBorrow)
                throw robix::DiagnosticFailure(error("Type004", "Borrowed type outside local binding", "reference type annotations are permitted only on local Var declarations"));
            expect("<");
            const auto target = type();
            expect(">");
            name = (name == "Ref" ? "$Ref:" : "$MutRef:") + target;
        } else if (name == "Array") {
            name = arrayType();
        } else if (typeBindings.count(name)) {
            name = typeBindings.at(name);
        } else if (!parameterType.empty() && name == parameterType) {
            name = "$T";
        } else {
            name = resolveTypeAlias(referenceName(std::move(name)));
            if (typeTemplates.count(name)) name = specialize(name);
            if (!rx_kernel_type(name.c_str()) && !exitCodeType(name) && !classes.count(name) &&
                !enums.count(name) && !interfaces.count(name) && !arrayTypes.count(name) && !nullableType(name) && name != "$Unary") {
                auto issue = error("Type001", "Unknown type", "unknown type '" + name + "'");
                issue.span = robix::SourceSpan::at(sourcePath, source, first, last, sourceLineOffset, sourceColumnOffset);
                throw robix::DiagnosticFailure(std::move(issue));
            }
        }
        if (!allowInterface && interfaces.count(name))
            throw robix::DiagnosticFailure(error("Type004", "Invalid interface type position", "interface types require a parameter position"));
        if (!allowOwner) requireCopyableType(name);
        if (name == "Void" && !allowVoid) throw std::runtime_error("Void is only a return type");
        if (name == "Never" && !allowNever)
            throw robix::DiagnosticFailure(error("Type004", "Invalid Never type position", "Never is a named function result type"));
        if (token == "?") {
            if (!nullableElement(name))
                throw robix::DiagnosticFailure(error("Type004", "Invalid nullable type", name + " cannot carry nullable storage"));
            advance();
            return name + "?";
        }
        return name;
    }

    static bool nullableType(const std::string& type) {
        return !type.empty() && type.back() == '?';
    }

    static bool nullableAddress(const std::string& type) {
        return type == "Ptr" || textType(type);
    }

    bool nullableElement(const std::string& type) const {
        if (nullableAddress(type) || constantScalar(type) || enums.count(type) || arrayTypes.count(type)) return true;
        const auto object = classes.find(type);
        return object != classes.end() && !object->second.destructor;
    }

    Value optionalNone(const std::string& type) {
        return {type, nullableAddress(type.substr(0, type.size() - 1)) ? "null" :
            emit("insertvalue " + irType(type) + " undef, i1 false, 0")};
    }

    Value optionalSome(const Value& value) {
        if (value.freshOwner || !nullableElement(value.type))
            throw robix::DiagnosticFailure(error("Null001", "Invalid nullable payload", value.type));
        const auto type = value.type + "?";
        if (nullableAddress(value.type)) return {type, value.operand};
        const auto layout = irType(type);
        const auto present = emit("insertvalue " + layout + " poison, i1 true, 0");
        return {type, emit("insertvalue " + layout + " " + present + ", " +
            irType(value.type) + " " + value.operand + ", 1")};
    }

    std::string optionalPresent(const Value& value) {
        if (nullableAddress(value.type.substr(0, value.type.size() - 1)))
            return emit("icmp ne ptr " + value.operand + ", null");
        return emit("extractvalue " + irType(value.type) + " " + value.operand + ", 0");
    }

    Value optionalPayload(const Value& value) {
        const auto inner = value.type.substr(0, value.type.size() - 1);
        return {inner, nullableAddress(inner) ? value.operand : emit("extractvalue " +
            irType(value.type) + " " + value.operand + ", 1")};
    }

    Value requirePresent(const Value& value) {
        const auto present = optionalPresent(value);
        trapUnless(emit("xor i1 " + present + ", true"), "nullable");
        return optionalPayload(value);
    }

    static unsigned integerWidth(const std::string& type) {
        if (!rx_kernel_type(type.c_str())) return 0;
        if (type == "ISize" || type == "USize") return sizeof(void *) * 8;
        if (type.rfind("Int", 0) == 0) return std::stoul(type.substr(3));
        if (type.rfind("UInt", 0) == 0) return std::stoul(type.substr(4));
        return 0;
    }

    static std::string numericText(std::string text) {
        text.erase(std::remove(text.begin(), text.end(), '_'), text.end());
        return text;
    }

    static Value integerLiteral(const std::string& type, const std::string& text, bool negative = false) {
        const auto bits = integerWidth(type);
        const auto number = numericText(text);
        const auto base = robix::integerBase(number);
        uint64_t value = 0;
        const auto end = number.data() + number.size();
        const auto parsed = std::from_chars(number.data() + (base == 10 ? 0 : 2), end, value, base);
        const bool sign = type.front() == 'I';
        uint64_t limit = UINT64_MAX;
        if (sign) limit = (uint64_t{1} << (bits - 1)) - !negative;
        else if (bits < 64) limit = (uint64_t{1} << bits) - 1;
        if (parsed.ec != std::errc{} || parsed.ptr != end || value > limit || (negative && !sign))
            throw std::runtime_error("literal exceeds " + type + " range");
        return {type, (negative && value ? "-" : "") + std::to_string(value)};
    }

    static int decimalOrder(const std::string& number) {
        const auto start = !number.empty() && number[0] == '-' ? 1u : 0u;
        const auto exponent = number.find_first_of("eE");
        const auto end = exponent == std::string::npos ? number.size() : exponent;
        int whole = 0, leading = 0;
        bool point = false, nonzero = false;
        for (size_t index = start; index < end; ++index) {
            if (number[index] == '.') { point = true; continue; }
            if (!point) ++whole;
            if (!nonzero && number[index] == '0') ++leading;
            else nonzero = true;
        }
        if (!nonzero) return std::numeric_limits<int>::min();
        int power = 0;
        if (exponent != std::string::npos) {
            auto index = exponent + 1;
            const bool negative = number[index] == '-';
            if (negative || number[index] == '+') ++index;
            for (; index < number.size() && power < 10000000; ++index) power = power * 10 + number[index] - '0';
            if (negative) power = -power;
        }
        return whole - leading - 1 + power;
    }

    template<class Real>
    static double parseFloat(const std::string& text, const std::string& type) {
        Real number = 0;
        const auto end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data(), end, number, std::chars_format::general);
        const auto order = decimalOrder(text);
        if (parsed.ec == std::errc::result_out_of_range || (number == 0 && order != std::numeric_limits<int>::min())) {
            if (order == std::numeric_limits<int>::min()) return text.front() == '-' ? -0.0 : 0.0;
            throw std::runtime_error("floating-point literal " + std::string(order < 0 ? "underflow" : "overflow") + " for " + type);
        }
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            throw std::runtime_error("expected a decimal floating-point literal");
        return static_cast<double>(number);
    }

    static Value floatingValue(const std::string& type, double number) {
        uint64_t bits;
        std::memcpy(&bits, &number, sizeof bits);
        char hex[19];
        std::snprintf(hex, sizeof hex, "0x%016llX", static_cast<unsigned long long>(bits));
        return {type, hex};
    }

    static Value floatLiteral(const std::string& type, std::string text, bool negative = false) {
        uint64_t bits;
        if (text == "Infinity" || text == "NaN") {
            bits = text == "Infinity" ? UINT64_C(0x7ff0000000000000) : UINT64_C(0x7ff8000000000000);
            if (negative) bits |= UINT64_C(0x8000000000000000);
        } else {
            text = numericText(std::move(text));
            if (negative) text.insert(text.begin(), '-');
            return floatingValue(type, type == "Float32" ? parseFloat<float>(text, type) : parseFloat<double>(text, type));
        }
        char hex[19];
        std::snprintf(hex, sizeof hex, "0x%016llX", static_cast<unsigned long long>(bits));
        return {type, hex};
    }

    Value parsedLiteral(const std::string& type, const std::string& spelling, bool negative, size_t start, size_t end) const {
        try {
            return integerWidth(type) ? integerLiteral(type, spelling, negative) : floatLiteral(type, spelling, negative);
        } catch (const std::runtime_error& failure) {
            const std::string message = failure.what();
            const auto code = integerWidth(type) ? "Numeric001" :
                message.find("underflow") != std::string::npos ? "Numeric003" : "Numeric002";
            auto issue = error(code, "Numeric literal out of range", message);
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            throw robix::DiagnosticFailure(std::move(issue));
        }
    }

    static Value constantIntegerArithmetic(const std::string& op, const Value& left, const Value& right) {
        const auto fail = [&] { throw std::runtime_error(left.type + " arithmetic overflow"); };
        const auto magnitude = [](const std::string& number) {
            return std::stoull(number.front() == '-' ? number.substr(1) : number);
        };
        const uint64_t a = magnitude(left.operand), b = magnitude(right.operand);
        const bool low = left.operand.front() == '-';
        const bool high = (right.operand.front() == '-') != (op == "-");
        uint64_t result;
        bool negative;
        if (op == "*") {
            if (b && a > UINT64_MAX / b) fail();
            result = a * b;
            negative = low != high;
        } else if (low == high) {
            if (a > UINT64_MAX - b) fail();
            result = a + b;
            negative = low;
        } else {
            result = a >= b ? a - b : b - a;
            negative = a >= b ? low : high;
        }
        try {
            return integerLiteral(left.type, std::to_string(result), negative && result);
        } catch (const std::runtime_error&) {
            fail();
            throw;
        }
    }

    Value arithmetic(const std::string& opcode, const Value& left, const Value& right,
                     const std::string& policy) {
        const auto width = integerWidth(left.type);
        if (!width || left.type != right.type)
            throw std::runtime_error("integer arithmetic requires matching types");
        if (literalOperand(left) && literalOperand(right)) {
            const auto op = opcode == "add" ? "+" : opcode == "sub" ? "-" : "*";
            if (policy == "Wrapping") {
                const auto a = integerBits(left), b = integerBits(right);
                return bitPattern(left.type, opcode == "add" ? a + b : opcode == "sub" ? a - b : a * b);
            }
            try {
                return constantIntegerArithmetic(op, left, right);
            } catch (const std::runtime_error&) {
                if (policy != "Saturating") throw;
                if (left.type.front() != 'I')
                    return {left.type, opcode == "sub" ? "0" : std::to_string(integerMask(width))};
                const bool negative = opcode == "mul" ?
                    (left.operand.front() == '-') != (right.operand.front() == '-') : left.operand.front() == '-';
                const auto signBit = uint64_t{1} << (width - 1);
                return {left.type, negative ? "-" + std::to_string(signBit) : std::to_string(signBit - 1)};
            }
        }
        const auto native = irType(left.type);
        const auto operands = native + " " + left.operand + ", " + right.operand;
        if (policy == "Wrapping") return {left.type, emit(opcode + " " + operands)};

        const bool signedType = left.type.front() == 'I';
        const auto wide = "i" + std::to_string(width * 2);
        const auto extend = signedType ? "sext " : "zext ";
        const auto a = emit(extend + native + " " + left.operand + " to " + wide);
        const auto b = emit(extend + native + " " + right.operand + " to " + wide);
        const auto result = emit(opcode + " " + wide + " " + a + ", " + b);
        const auto max = std::to_string(signedType ? ((uint64_t{1} << (width-1))-1) :
                                       width == 64 ? UINT64_MAX : ((uint64_t{1} << width)-1));
        const auto min = signedType ? "-" + std::to_string(uint64_t{1} << (width-1)) : "0";
        const auto above = emit(std::string(signedType || opcode == "sub" ? "icmp sgt " : "icmp ugt ") +
                                wide + " " + result + ", " + max);
        const auto below = signedType || opcode == "sub" ?
            emit("icmp slt " + wide + " " + result + ", " + min) : "0";
        auto clamped = result;
        if (policy == "Saturating") {
            clamped = emit("select i1 " + above + ", " + wide + " " + max + ", " + wide + " " + clamped);
            clamped = emit("select i1 " + below + ", " + wide + " " + min + ", " + wide + " " + clamped);
        } else {
            trapUnless(emit("or i1 " + above + ", " + below), "overflow");
        }
        return {left.type, emit("trunc " + wide + " " + clamped + " to " + native)};
    }

    std::string bufferElement() {
        const auto name = identifier();
        const auto* item = allocation(name);
        if (!item || item->address.empty() || (item->kind != "buffer" && item->kind != "pinned"))
            throw std::runtime_error("expected a live buffer: '" + name + "'");
        const auto& buffer = *item;
        expect(",");
        const auto index = typedValue("Int32");
        if (buffer.kind == "pinned") {
            trapUnless(emit("icmp uge i32 " + index.operand + ", " + buffer.extent), "pinnedBounds");
            const auto address = pinnedData(buffer);
            return emit("getelementptr i32, ptr " + address + ", i32 " + index.operand);
        }
        if (!index.operand.empty() && index.operand.find_first_not_of("-0123456789") == std::string::npos) {
            const auto value = std::stoll(index.operand);
            if (value < 0 || value >= buffer.capacity)
                throw std::runtime_error("buffer index " + index.operand + " out of bounds for '" + buffer.name + "'");
        } else {
            // Unsigned comparison rejects negative signed indices as well.
            trapUnless(emit("icmp uge i32 " + index.operand + ", " + std::to_string(buffer.capacity)),
                       "bounds");
        }
        const auto layout = "[" + std::to_string(buffer.capacity) + " x i32]";
        return emit("getelementptr " + layout + ", ptr " + buffer.address + ", i32 0, i32 " + index.operand);
    }

    void checkCellBorrow(const std::string& name, bool exclusive) {
        checkBorrow("$cell:" + name, exclusive);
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
                throw std::runtime_error("conflicting access to borrowed binding '" +
                                         (name.rfind("$cell:", 0) == 0 ? name.substr(6) : name) + "'");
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
        if (!functions.at(name).thrown.empty())
            throw std::runtime_error("a throwing function requires a direct checked call");
        declareCallable();
        auto target = "@" + symbol(name);
        if (!bound) {
            const auto wrapper = "@callable." + name;
            if (callableAdapters.insert(name).second)
                definitions += "define internal i32 " + wrapper + "(i32 %capture, i32 %argument) {\n"
                               "  %result = call i32 " + target + "(i32 %argument)\n  ret i32 %result\n}\n";
            target = wrapper;
        }
        const auto code = emit("insertvalue %callable poison, ptr " + target + ", 0");
        return {"$Unary", emit("insertvalue %callable " + code + ", i32 " + capture + ", 1")};
    }

    std::string constructorCall(const std::string& name, const Class& cls) {
        if (cls.constructors.empty()) return aggregate(name, cls);
        std::vector<Value> arguments;
        size_t selected = 0;
        if (cls.constructors.size() == 1) {
            arguments = readArguments(cls.constructors.front());
        } else {
            expect("(");
            std::vector<std::string> types;
            while (token != ")") {
                arguments.push_back(value());
                types.push_back(arguments.back().type);
                if (token == ")") break;
                expect(",");
                if (token == ")")
                    throw robix::DiagnosticFailure(error("Lifecycle001", "Missing constructor argument", name));
            }
            expect(")");
            const auto match = std::find_if(cls.constructors.begin(), cls.constructors.end(),
                [&](const Signature& constructor) { return constructor.parameters == types; });
            if (match == cls.constructors.end())
                throw robix::DiagnosticFailure(error("Lifecycle001", "No matching constructor", name));
            selected = static_cast<size_t>(std::distance(cls.constructors.begin(), match));
        }
        return emit("call " + irType(name) + " @" + name + ".$constructor." + std::to_string(selected) +
                    "(" + methodOperands(arguments) + ")");
    }

    std::string aggregate(const std::string& name, const Class& cls, const std::string& baseObject = {}) {
        const auto layout = irType(name);
        std::vector<Value> initializers;
        bool needsComma = false;
        const size_t inherited = baseObject.empty() ? 0 : classes.at(cls.base).fields.size();
        for (size_t index = 0; index < cls.fields.size(); ++index) {
            const auto& field = cls.fields[index];
            if (field.padding) { initializers.push_back({field.type, "zeroinitializer"}); continue; }
            if (index < inherited) {
                initializers.push_back({field.type, emit("extractvalue " + irType(cls.base) + " " +
                                                        baseObject + ", " + std::to_string(index))});
                continue;
            }
            if (token == ")")
                throw robix::DiagnosticFailure(error("Lifecycle001", "Missing field initializer", "expected a value for " + field.name));
            if (needsComma) expect(",");
            needsComma = true;
            initializers.push_back(typedValue(field.ownership.empty() ? field.type : "Int32"));
        }
        // Evaluate every initializer before acquiring fields. Once acquisition
        // starts, each allocation failure can release the exact initialized prefix.
        // Every field is inserted below. Class identity is assigned by the caller.
        // An undef seed also avoids an aggregate constant in LLVM's interpreter.
        std::string object = "undef";
        for (size_t index = 0; index < cls.fields.size(); ++index) {
            const auto& declaration = cls.fields[index];
            auto& field = initializers[index];
            if (!declaration.ownership.empty()) {
                const auto address = newCell(field);
                trackAllocation({declaration.name, address, false, {}});
                field = {"Ptr", address};
            }
            object = emit("insertvalue " + layout + " " + object + ", " + irType(field.type) +
                          " " + field.operand + ", " + std::to_string(index));
        }
        return object;
    }

    void requireHardware(const std::string& operation) {
        if (!hardwarePermission)
            throw std::runtime_error(operation + " requires Permit Hardware");
        nativeHardwareUsed = true;
    }

    void checkAtomicAlignment(const std::string& address) {
        const auto native = irType("USize");
        const auto bits = emit("ptrtoint ptr " + address + " to " + native);
        const auto low = emit("and " + native + " " + bits + ", 3");
        trapUnless(emit("icmp ne " + native + " " + low + ", 0"), "atomicAlignment");
    }

    std::string pinnedData(const Allocation& storage) {
        declareMemoryService("@rx_mem_pinned_data", "ptr", "ptr");
        return emit("call ptr @rx_mem_pinned_data(ptr " + storage.address + ")");
    }

    std::string assemblyString() {
        if (token.size() < 2 || token.front() != '"')
            throw std::runtime_error("expected quoted assembly text or constraints");
        const auto text = decodedLiteral(token);
        advance();
        return text;
    }

    Value inlineAssembly(bool statement) {
        requireHardware("Asm");
        expect("Asm"); expect("(");
        const auto text = assemblyString();
        expect(",");
        const auto constraints = assemblyString();
        expect(",");
        const auto effects = token;
        advance();
        expect(",");
        if (token != "NoOwnership")
            throw std::runtime_error("inline Asm requires NoOwnership; use an assembly allocator contract");
        advance();
        const AssemblyExtension assembly(constraints, effects, !statement);
        std::string arguments;
        for (const auto& constraint : assembly.inputs) {
            expect(",");
            const auto operand = value();
            if (operand.type != "Int32" && (operand.type != "Ptr" || !assembly.memory))
                throw std::runtime_error("Asm operands require Int32 or a Ptr with a memory contract");
            if (constraint == "i" && (operand.type != "Int32" ||
                operand.operand.empty() || operand.operand.find_first_not_of("-0123456789") != std::string::npos))
                throw std::runtime_error("Asm immediate constraint requires a compile-time Int32");
            if (constraint == "0" && operand.type != "Int32")
                throw std::runtime_error("Asm tied input must match the Int32 output");
            if (!arguments.empty()) arguments += ", ";
            arguments += irType(operand.type) + " " + operand.operand;
        }
        expect(")");
        const auto call = std::string("call ") + (statement ? "void" : "i32") +
            " asm sideeffect alignstack \"" + text + "\", \"" + constraints + "\"(" + arguments + ")";
        if (!statement) return {"Int32", emit(call)};
        instructions += "  " + call + "\n";
        return {"Void", ""};
    }

    Value rawExpression(std::string operation) {
        expect(operation);
        expect("(");
        const auto native = irType("USize");
        if (operation == "InterruptAddress") {
            requireHardware(operation);
            const auto name = identifier();
            expect(")");
            if (!interruptHandlers.count(name)) throw std::runtime_error("unknown interrupt handler '" + name + "'");
            return {"Ptr", "@Robix." + name};
        }
        if (operation == "DmaTransfer") {
            requireHardware(operation);
            const auto name = identifier();
            const auto contract = dmaContracts.find(name);
            if (contract == dmaContracts.end()) throw std::runtime_error("unknown DMA contract '" + name + "'");
            expect(",");
            const auto& storage = handle(identifier(), "pinned");
            expect(")");
            // The trusted callback must finish or cancel all device activity
            // before returning, including on a false result. It owns the bus
            // mapping and cache synchronization. Robix retains the page lock.
            const auto address = pinnedData(storage);
            return {"Bool", emit("call i1 @" + symbol(contract->second.first) + "(ptr " + address +
                                  ", " + irType("USize") + " " + storage.bytes + ", i32 " +
                                  std::to_string(contract->second.second) + ")")};
        }
        if (operation == "AddressFrom") {
            requireHardware(operation);
            const auto bits = typedValue("USize");
            expect(")");
            return {"Ptr", emit("inttoptr " + native + " " + bits.operand + " to ptr")};
        }
        if (operation == "BufferAddress") {
            const auto address = handle(identifier(), "buffer").address;
            expect(")");
            return {"Ptr", address};
        }
        if (operation == "FunctionAddress") {
            const auto name = identifier();
            expect(")");
            const auto found = functions.find(name);
            if (found == functions.end() || overloads.count(name) || genericFunctions.count(name) ||
                constantGenerics.count(name) || infixFunctions.count(name) || callingConventions.count(name) ||
                !found->second.thrown.empty() ||
                found->second.parameters != std::vector<std::string>{"Int32"} ||
                found->second.result != "Int32")
                throw std::runtime_error("FunctionAddress requires a default-ABI Function(Int32): Int32");
            return {"Ptr", "@" + symbol(name)};
        }
        const auto address = typedValue("Ptr").operand;
        if (operation == "Offset") {
            expect(",");
            const auto offset = typedValue("ISize");
            expect(")");
            return {"Ptr", emit("getelementptr i8, ptr " + address + ", " + native + " " + offset.operand)};
        }
        if (operation == "AddressOf") {
            expect(")");
            return {"USize", emit("ptrtoint ptr " + address + " to " + native)};
        }
        if (operation == "CallNative") {
            expect(",");
            const auto value = typedValue("Int32");
            expect(")");
            return {"Int32", emit("call i32 " + address + "(i32 " + value.operand + ")")};
        }
        requireHardware(operation);
        if (operation == "AtomicAdd") {
            expect(",");
            const auto value = typedValue("Int32");
            expect(")");
            checkAtomicAlignment(address);
            return {"Int32", emit("atomicrmw add ptr " + address + ", i32 " + value.operand + " seq_cst")};
        }
        expect(")");
        if (operation == "AtomicLoad") {
            checkAtomicAlignment(address);
            return {"Int32", emit("load atomic i32, ptr " + address + " seq_cst, align 4")};
        }
        return loadValue("Int32", address, 1, robix::ir::Access::Volatile);
    }

    void rawStatement(const std::string& operation) {
        expect(operation); expect("(");
        if (operation == "SimdAdd4") {
            const auto destination = handle(identifier(), "buffer");
            expect(",");
            const auto left = handle(identifier(), "buffer");
            expect(",");
            const auto right = handle(identifier(), "buffer");
            expect(")");
            requireHardware(operation);
            if (destination.capacity < 4 || left.capacity < 4 || right.capacity < 4)
                throw std::runtime_error("SimdAdd4 requires four initialized elements per buffer");
            const auto a = emit("load <4 x i32>, ptr " + left.address + ", align 1");
            const auto b = emit("load <4 x i32>, ptr " + right.address + ", align 1");
            const auto result = emit("add <4 x i32> " + a + ", " + b);
            instructions += "  store <4 x i32> " + result + ", ptr " + destination.address + ", align 1\n";
            return;
        }
        if (operation == "MemoryBarrier") {
            expect(")");
            requireHardware(operation);
            instructions += "  fence seq_cst\n";
            return;
        }
        const auto address = typedValue("Ptr").operand;
        expect(",");
        const auto data = typedValue("Int32").operand;
        expect(")");
        if (operation != "Store") requireHardware(operation);
        if (operation == "AtomicStore") {
            checkAtomicAlignment(address);
            instructions += "  store atomic i32 " + data + ", ptr " + address + " seq_cst, align 4\n";
        } else storeValue({"Int32", data}, address, 1, robix::ir::Access::Volatile);
    }

    Value swapEndian(const Value& data) {
        const auto width = integerWidth(data.type);
        if (!width || width % 8) throw std::runtime_error("SwapEndian requires an integer value");
        if (width == 8) return data;
        const auto layout = irType(data.type);
        std::string result = "0";
        for (unsigned index = 0; index < width; index += 8) {
            auto byte = index ? emit("lshr " + layout + " " + data.operand + ", " + std::to_string(index)) :
                                data.operand;
            byte = emit("and " + layout + " " + byte + ", 255");
            const auto destination = width - index - 8;
            if (destination) byte = emit("shl " + layout + " " + byte + ", " + std::to_string(destination));
            result = emit("or " + layout + " " + result + ", " + byte);
        }
        return {data.type, result};
    }

    Value foreignCall(bool statement) {
        if (!external.count(token)) throw std::runtime_error("Unsafe call requires an Extern function");
        const bool prior = unsafeForeignCall;
        unsafeForeignCall = true;
        auto result = primary(statement);
        unsafeForeignCall = prior;
        return result;
    }

    Value anonymousFunction() {
        std::string capture;
        Value captured{"Int32", "0"};
        if (token == "[") {
            advance();
            if (token == "Ref" || token == "MutRef" || token == "Move" || token == "Mut")
                throw robix::DiagnosticFailure(error("Callable001", "Invalid closure capture",
                                                    "capture one Int32 by value; reference, mutable, and ownership captures are unsupported"));
            capture = identifier();
            const auto source = locals.find(capture);
            if (source == locals.end() || source->second.type != "Int32" || !source->second.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Callable001", "Invalid closure capture", "expected an existing Int32 local"));
            checkBorrow(capture);
            captured = mutableSlots.count(capture) ? loadValue("Int32", mutableSlots.at(capture)) : source->second;
            expect("]");
        }
        expect("(");
        const auto parameter = identifier();
        if (parameter == capture)
            throw robix::DiagnosticFailure(error("Callable001", "Duplicate closure binding", parameter));
        if (token == ":") {
            advance();
            if (type() != "Int32") throw std::runtime_error("anonymous parameters must be Int32");
        }
        expect(")");
        if (token == ":" || token == "->") {
            advance();
            if (type() != "Int32") throw std::runtime_error("anonymous results must be Int32");
        }
        const bool expression = token == "=>";
        expect(expression ? "=>" : "{");
        if (!expression) expect("Return");
        const auto name = "$anonymous." + std::to_string(nextRegister++);
        auto outerLocals = std::exchange(locals, {});
        auto outerSlots = std::exchange(mutableSlots, {});
        auto outerInstructions = std::exchange(instructions, {});
        auto outerStorage = std::exchange(entryStorage, {});
        auto outerAllocations = std::exchange(allocations, {});
        auto outerThrows = std::exchange(functionThrows, {});
        auto outerHandlers = std::exchange(catchTargets, {});
        auto outerMember = std::exchange(memberOwner, {});
        auto outerTrace = std::exchange(traceFrame, {});
        auto outerFunction = std::exchange(activeFunction, name);
        const auto outerScope = std::exchange(allocationScope, 0);
        const auto outerUnsafe = std::exchange(unsafeForeignCall, false);
        locals.emplace(parameter, Value{"Int32", "%argument"});
        if (!capture.empty()) locals.emplace(capture, Value{"Int32", "%capture"});
        const auto result = typedValue("Int32");
        if (!expression) { expect(";"); expect("}"); }
        definitions += "define internal i32 @" + name + "(i32 %capture, i32 %argument) {\n" +
                       entryStorage + instructions.lower() + "  ret i32 " + result.operand + "\n}\n";
        locals = std::move(outerLocals);
        mutableSlots = std::move(outerSlots);
        instructions = std::move(outerInstructions);
        entryStorage = std::move(outerStorage);
        allocations = std::move(outerAllocations);
        functionThrows = std::move(outerThrows);
        catchTargets = std::move(outerHandlers);
        memberOwner = std::move(outerMember);
        traceFrame = std::move(outerTrace);
        activeFunction = std::move(outerFunction);
        allocationScope = outerScope;
        unsafeForeignCall = outerUnsafe;
        declareCallable();
        const auto code = emit("insertvalue %callable poison, ptr @" + name + ", 0");
        return {"$Unary", emit("insertvalue %callable " + code + ", i32 " + captured.operand + ", 1")};
    }

    static bool constantScalar(const std::string& type) {
        return integerWidth(type) || type == "Bool" || type == "Char" ||
               type == "Float32" || type == "Float64";
    }

    static bool constantArithmeticName(const std::string& spelling) {
        for (const std::string policy : {"Checked", "Wrapping", "Saturating"})
            for (const std::string operation : {"Add", "Subtract", "Multiply"})
                if (spelling == policy + operation) return true;
        return false;
    }

    static bool literalOperand(const Value& value) {
        return !value.operand.empty() &&
               (value.operand.front() == '-' || rx_digit(value.operand.front()));
    }

    static double constantFloat(const Value& value) {
        const uint64_t bits = std::stoull(value.operand, nullptr, 16);
        double number;
        std::memcpy(&number, &bits, sizeof number);
        return number;
    }

    Value evaluateConstant(const std::string& name, const std::vector<Value>& arguments) {
        if (!std::all_of(arguments.begin(), arguments.end(), literalOperand))
            throw robix::DiagnosticFailure(error("Binding004", "Constant function requires static arguments",
                                                "each argument must evaluate to a compile-time scalar"));
        const auto& function = constantFunctions.at(name);
        if (++constantDepth > 64)
            throw robix::DiagnosticFailure(error("Binding004", "Constant evaluation limit", "constant calls exceed 64 nested evaluations"));
        auto savedSource = std::exchange(source, function.expression);
        auto savedPath = std::exchange(sourcePath, function.file);
        auto savedScope = std::exchange(packageScope, function.scope);
        auto savedPackage = std::exchange(activePackage, function.package);
        auto savedLegacy = std::exchange(legacyPackage, function.legacy);
        auto savedToken = std::move(token);
        const auto savedPosition = std::exchange(position, 0), savedStart = tokenStart;
        const auto savedLine = std::exchange(sourceLineOffset, function.line);
        const auto savedColumn = std::exchange(sourceColumnOffset, function.column);
        auto savedLocals = std::move(locals);
        locals.clear();
        for (size_t index = 0; index < arguments.size(); ++index)
            locals.emplace(function.parameters[index], arguments[index]);
        advance();
        const auto before = instructions.size();
        auto result = typedValue(functions.at(name).result);
        expect("");
        if (instructions.size() != before)
            throw robix::DiagnosticFailure(error("Binding004", "Constant evaluation requires static operands",
                                                "the expression requires runtime evaluation"));
        source = std::move(savedSource);
        sourcePath = std::move(savedPath);
        packageScope = std::move(savedScope);
        activePackage = std::move(savedPackage);
        legacyPackage = std::move(savedLegacy);
        token = std::move(savedToken);
        position = savedPosition;
        tokenStart = savedStart;
        sourceLineOffset = savedLine;
        sourceColumnOffset = savedColumn;
        locals = std::move(savedLocals);
        --constantDepth;
        return result;
    }

    std::vector<Value> readArguments(const Signature& sig, std::string* concrete = nullptr) {
        expect("(");
        std::vector<Value> arguments(sig.parameters.size());
        bool named = false;
        size_t index = 0;
        while (token != ")") {
            const auto next = nextLexeme();
            if (next.kind == robix::TokenKind::Colon && !token.empty() && rx_ident_start(token.front())) {
                const auto name = identifier();
                expect(":");
                const auto parameter = std::find(sig.names.begin(), sig.names.end(), name);
                if (parameter == sig.names.end())
                    throw robix::DiagnosticFailure(error("Call001", "Unknown argument name", name));
                index = static_cast<size_t>(std::distance(sig.names.begin(), parameter));
                named = true;
            } else if (named) {
                throw robix::DiagnosticFailure(error("Call001", "Misplaced positional argument", "place positional arguments before named arguments"));
            }
            if (index >= arguments.size() || !arguments[index].type.empty())
                throw robix::DiagnosticFailure(error("Call001", "Invalid argument list", "extra or duplicate argument"));
            const auto& formal = sig.parameters[index];
            if (formal == "$OwnedCell") {
                if (conditionalExpressionDepth)
                    throw robix::DiagnosticFailure(error("Call001", "Conditional ownership transfer", "move the owner in an explicit statement scope"));
                expect("Move"); expect("(");
                const auto owner = identifier();
                expect(")");
                const auto& item = liveAllocation(owner);
                requireCurrentScope(item);
                if (item.manual || item.release != "@free" || item.kind != "cell")
                    throw robix::DiagnosticFailure(error("Call001", "Incompatible ownership transfer",
                                                        "expected an automatically managed standard cell"));
                arguments[index++] = {formal, item.address, "$cell:" + owner};
            } else {
                if (formal == "$T" && concrete && concrete->empty()) {
                    auto inferred = concreteValue(value());
                    requireCopyableType(inferred.type);
                    if (inferred.freshOwner || !inferred.borrowedFrom.empty())
                        throw robix::DiagnosticFailure(error("Generic001", "Cannot infer a generic borrow or owner", inferred.type));
                    *concrete = inferred.type;
                    arguments[index++] = std::move(inferred);
                } else {
                    arguments[index++] = interfaces.count(formal) ? interfaceArgument(formal) :
                        typedValue(formal == "$T" && concrete ? *concrete : formal);
                }
            }
            if (token != ",") break;
            advance();
            if (token == ")") throw robix::DiagnosticFailure(error("Call001", "Missing argument", "a comma must be followed by an argument"));
        }
        expect(")");
        for (size_t i = 0; i < arguments.size(); ++i) {
            if (arguments[i].type.empty()) {
                if (i >= sig.defaults.size() || sig.defaults[i].type.empty())
                    throw robix::DiagnosticFailure(error("Call001", "Missing required argument", i < sig.names.size() ? sig.names[i] : std::to_string(i + 1)));
                arguments[i] = sig.defaults[i];
            }
            for (size_t j = 0; j < i; ++j) {
                const auto& arg = arguments[i];
                const auto& prior = arguments[j];
                if (!arg.borrowedFrom.empty() && arg.borrowedFrom == prior.borrowedFrom &&
                    (mutableReference(arg) || mutableReference(prior) ||
                     arg.type == "$OwnedCell" || prior.type == "$OwnedCell"))
                    throw robix::DiagnosticFailure(error("Call001", "Conflicting reference arguments", arg.borrowedFrom));
            }
        }
        return arguments;
    }

    std::vector<Value> readVariadicArguments(const Signature& sig) {
        expect("(");
        std::vector<Value> arguments;
        const size_t fixed = sig.parameters.size() - 1;
        for (size_t i = 0; i < fixed; ++i) {
            if (i) expect(",");
            arguments.push_back(typedValue(sig.parameters[i]));
        }
        if (fixed && token != ")") expect(",");
        std::vector<Value> items;
        while (token != ")") {
            if (token == "...") {
                advance();
                const auto array = value();
                const auto declaration = arrayTypes.find(array.type);
                if (declaration == arrayTypes.end() || declaration->second.first != "Int32")
                    throw robix::DiagnosticFailure(error("Call001", "Invalid expansion", "variadic expansion requires an Array<Int32, N>"));
                const auto expanded = structuralFields(array);
                items.insert(items.end(), expanded.begin(), expanded.end());
            } else {
                items.push_back(typedValue("Int32"));
            }
            if (items.size() > 1024)
                throw robix::DiagnosticFailure(error("Call001", "Too many variadic arguments", "the pack accepts up to 1024 values"));
            if (token != ",") break;
            advance();
            if (token == ")")
                throw robix::DiagnosticFailure(error("Call001", "Missing variadic argument", "a comma must be followed by an argument"));
        }
        expect(")");
        const auto layout = "[" + std::to_string(items.size()) + " x i32]";
        std::string buffer = "null";
        if (!items.empty()) {
            buffer = reserveEntry(layout);
            for (size_t index = 0; index < items.size(); ++index) {
                const auto target = emit("getelementptr " + layout + ", ptr " + buffer + ", i32 0, i32 " + std::to_string(index));
                storeValue(items[index], target);
            }
        }
        auto pack = emit("insertvalue { ptr, i32 } poison, ptr " + buffer + ", 0");
        pack = emit("insertvalue { ptr, i32 } " + pack + ", i32 " + std::to_string(items.size()) + ", 1");
        arguments.push_back({"$ArgumentPack", pack});
        return arguments;
    }

    Value primary(bool statement = false, const std::string& numericContext = {}) {
        const auto extension = expressionSyntax.find(locals.count(token) || constantContext || constantBody ?
                                                    std::string{} : syntaxKey(token));
        if (extension != expressionSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { return primary(statement, numericContext); });

        const auto start = tokenStart, end = position;
        auto spelling = token;
        advance();
        if (readingTestSubject && spelling == "Main" && !locals.count(spelling)) spelling = "SubjectMain";
        if (!locals.count(spelling)) spelling = resolveTypeAlias(referenceName(std::move(spelling)));
        if ((constantContext || constantBody) && spelling != "(" && spelling != "-" && spelling != "True" &&
            spelling != "False" && !constantScalar(spelling) && !constants.count(spelling) &&
            !constantFunctions.count(spelling) && !locals.count(spelling) &&
            !constantArithmeticName(spelling) &&
            !(buildingClass && buildingClass->constants.count(spelling)) &&
            (spelling.empty() || (!rx_digit(spelling.front()) && spelling.front() != 39))) {
            auto issue = error("Binding004", "Invalid compile-time expression",
                               "use scalar literals, parameters, constants, or previously declared Const Function calls");
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (spelling == "Base" && token == "." && locals.count("This") && buildingClass && !buildingClass->base.empty()) {
            const auto& base = buildingClass->base;
            return {base, asBase(locals.at("This"), base)};
        }
        if (spelling == "This" && locals.count("This") && token != ".")
            throw robix::DiagnosticFailure(error("Interface001", "Invalid receiver use", "This must select an instance member"));
        if (spelling == "Function") return anonymousFunction();
        if (spelling == "IsType" || spelling == "AsType") {
            const bool test = spelling == "IsType";
            expect("(");
            const auto subject = value();
            expect(",");
            const auto requested = type(false, true, test);
            expect(")");
            if (subject.freshOwner) throw std::runtime_error("bind the destructible value before inspecting its type");
            if (test) {
                if (!isLet(subject)) return {"Bool", subject.type == requested ? "1" : "0"};
                return {"Bool", letTypeTest(subject, requested, "eq"), {}, false, {}, subject.operand, requested};
            }
            if (!isLet(subject) && subject.type != requested)
                throw robix::DiagnosticFailure(error("Let004", "Invalid type projection",
                                                    "AsType checks the current type without converting the value"));
            return concreteValue(subject, requested, true);
        }
        if (exitCodeType(spelling) || exitCatalogs.count(spelling)) {
            expect(".");
            const auto code = spelling + "." + identifier();
            const auto found = exitEntries.find(code);
            if (found == exitEntries.end())
                throw robix::DiagnosticFailure(error("Exit002", "Unknown exit code", "unknown exit code " + code));
            if (!validExitPlatform(found->second.platform))
                throw robix::DiagnosticFailure(error("Exit004", "Exit status targets another platform",
                                                    code + " requires " + found->second.platform));
            declareExitLayout();
            return {"ExitCode", "@robix.code." + code};
        }
        if (spelling == "ArgumentCount" || spelling == "ArgumentAt") {
            expect("(");
            const auto binding = identifier();
            const auto pack = locals.find(binding);
            if (pack == locals.end() || pack->second.type != "$ArgumentPack")
                throw robix::DiagnosticFailure(error("Call001", "Expected a variadic parameter", binding));
            const auto count = emit("extractvalue { ptr, i32 } " + pack->second.operand + ", 1");
            if (spelling == "ArgumentCount") {
                expect(")");
                return {"Int32", count};
            }
            expect(",");
            const auto index = typedValue("Int32");
            expect(")");
            trapUnless(emit("icmp uge i32 " + index.operand + ", " + count), "bounds");
            const auto buffer = emit("extractvalue { ptr, i32 } " + pack->second.operand + ", 0");
            return loadValue("Int32", emit("getelementptr i32, ptr " + buffer + ", i32 " + index.operand));
        }
        if (typeTemplates.count(spelling)) spelling = specialize(spelling);
        if (spelling == "Array") spelling = arrayType();
        if (const auto array = arrayTypes.find(spelling); array != arrayTypes.end()) {
            expect("(");
            const auto& [element, length] = array->second;
            const auto ir = irType(spelling);
            std::string operand = "poison";
            for (uint64_t index = 0; index < length; ++index) {
                if (index) expect(",");
                const auto item = typedValue(element);
                operand = emit("insertvalue " + ir + " " + operand + ", " +
                               irType(element) + " " + item.operand + ", " + std::to_string(index));
            }
            expect(")");
            return {spelling, operand};
        }
        if (spelling == "Asm") throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        if (spelling == "Await")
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
        if (stringSpelling(spelling)) {
            auto bytes = spelling.rfind("$\"", 0) == 0 ? interpolatedText(start, end) : decodedLiteral(spelling);
            while (stringSpelling(token)) {
                const auto next = token;
                const auto first = tokenStart, last = position;
                advance();
                bytes += next.rfind("$\"", 0) == 0 ? interpolatedText(first, last) : decodedLiteral(next);
            }
            return stringConstant(bytes);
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
            if (found == locals.end() || found->second.type == "$T" || isLet(found->second) ||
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
            const auto slot = reserveEntry(layout);
            instructions += "  store " + layout + " " + found->second.operand + ", ptr " + slot + "\n";
            return {type, slot, name};
        }
        if (spelling == "ReadRef") {
            expect("(");
            const auto reference = value();
            expect(")");
            const auto type = referenceType(reference);
            return loadValue(type, reference.operand, 1);
        }
        if (spelling == "SizeOf" || spelling == "AlignOf" || spelling == "OffsetOf") {
            expect("(");
            const auto name = type();
            const auto layout = irType(name);
            std::string offset;
            if (spelling == "SizeOf") offset = "getelementptr " + layout + ", ptr null, i32 1";
            else if (spelling == "AlignOf")
                offset = "getelementptr { i8, " + layout + " }, ptr null, i32 0, i32 1";
            else {
                expect(",");
                const auto field = identifier();
                if (!classes.count(name)) throw std::runtime_error("OffsetOf requires an aggregate type");
                const auto& fields = classes.at(name).fields;
                const auto found = std::find_if(fields.begin(), fields.end(), [&](const Field& item) {
                    return item.name == field;
                });
                if (found == fields.end()) throw std::runtime_error("unknown field in OffsetOf");
                checkFieldAccess(name, *found);
                offset = "getelementptr " + layout + ", ptr null, i32 0, i32 " +
                         std::to_string(std::distance(fields.begin(), found));
            }
            expect(")");
            return {"USize", emit("ptrtoint ptr " + emit(offset) + " to " + irType("USize"))};
        }
        if (spelling == "ReadBits" || spelling == "WriteBits") {
            expect("(");
            const auto word = typedValue("UInt32");
            expect(",");
            const auto offset = typedValue("Int32");
            expect(",");
            const auto width = typedValue("Int32");
            auto position = [](const Value& item) {
                if (item.operand.empty() || item.operand.find_first_not_of("0123456789") != std::string::npos)
                    throw std::runtime_error("bit field offset and width must be nonnegative constants");
                return std::stoul(item.operand);
            };
            const auto start = position(offset), count = position(width);
            if (start >= 32 || !count || count > 32 - start)
                throw std::runtime_error("bit field lies outside UInt32");
            const auto mask = count == 32 ? UINT32_MAX : (uint32_t{1} << count) - 1;
            if (spelling == "ReadBits") {
                expect(")");
                const auto shifted = emit("lshr i32 " + word.operand + ", " + std::to_string(start));
                return {"UInt32", emit("and i32 " + shifted + ", " + std::to_string(mask))};
            }
            expect(",");
            const auto inserted = typedValue("UInt32");
            expect(")");
            const auto clear = emit("and i32 " + word.operand + ", " + std::to_string(~(mask << start)));
            const auto masked = emit("and i32 " + inserted.operand + ", " + std::to_string(mask));
            const auto shifted = emit("shl i32 " + masked + ", " + std::to_string(start));
            return {"UInt32", emit("or i32 " + clear + ", " + shifted)};
        }
        if (spelling == "SwapEndian") {
            expect("(");
            auto result = swapEndian(value());
            expect(")");
            return result;
        }
        if (spelling == "Bind") {
            expect("(");
            const auto function = identifier();
            const auto found = functions.find(function);
            if (found == functions.end() || callingConventions.count(function) || unsafeExternals.count(function) || allocatorCallbacks.count(function) || overloads.count(function) || infixFunctions.count(function) ||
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
        if (spelling == "SameReference") {
            expect("(");
            const auto left = value();
            expect(",");
            const auto right = value();
            expect(")");
            if (referenceType(left) != referenceType(right))
                throw robix::DiagnosticFailure(error("Type002", "Incompatible reference types", "both references must designate the same type"));
            if (left.borrowedFrom == right.borrowedFrom) return {"Bool", "1"};
            return {"Bool", emit("icmp eq ptr " + left.operand + ", " + right.operand)};
        }
        if (spelling == "Hash") {
            expect("(");
            const auto subject = concreteValue(value());
            expect(")");
            return {"UInt64", hashValue(subject)};
        }
        if (spelling == "Copy") {
            expect("(");
            const auto subject = concreteValue(value());
            expect(")");
            if (!structuralType(subject.type) || subject.freshOwner)
                throw robix::DiagnosticFailure(error("Struct001", "Invalid value copy", "Copy requires a copyable struct or array"));
            return subject;
        }
        if (spelling == "Some") {
            expect("(");
            const auto context = nullableType(numericContext) ? numericContext.substr(0, numericContext.size() - 1) : "";
            auto payload = concreteValue(value(context));
            expect(")");
            return optionalSome(payload);
        }
        if (spelling == "Require") {
            expect("(");
            const auto optional = concreteValue(value());
            expect(")");
            if (!nullableType(optional.type))
                throw robix::DiagnosticFailure(error("Null001", "Expected a nullable value", optional.type));
            return requirePresent(optional);
        }
        if (spelling == "String" || spelling == "StringView") {
            expect("(");
            Value text;
            if (stringSpelling(token)) text = primary();
            else if (spelling == "StringView") text = typedValue("String");
            else throw std::runtime_error("String requires a literal");
            expect(")");
            text.type = spelling;
            return text;
        }
        if (!spelling.empty() && spelling.front() == 39) {
            const auto bytes = decodedLiteral(spelling);
            uint32_t scalar = 0;
            rx_scalar(bytes.data(), bytes.size(), &scalar);
            return {"Char", std::to_string(scalar)};
        }
        if (integerWidth(spelling) || spelling == "Float32" || spelling == "Float64") {
            if (integerWidth(spelling) && token == ".") {
                advance();
                const auto member = identifier();
                const auto width = integerWidth(spelling);
                const bool isSigned = spelling.front() == 'I';
                const auto signBit = uint64_t{1} << (width - 1);
                if (member == "Min") return {spelling, isSigned ? "-" + std::to_string(signBit) : "0"};
                if (member == "Max") return {spelling, std::to_string(isSigned ? signBit - 1 :
                                                       width == 64 ? UINT64_MAX : (uint64_t{1} << width) - 1)};
                throw robix::DiagnosticFailure(error("Type004", "Unknown primitive member", member));
            }
            expect("(");
            const auto literalStart = tokenStart;
            const bool negative = token == "-";
            if (negative) advance();
            const auto number = token;
            const auto literalEnd = position;
            const auto kind = robix::lex(number, 0).kind;
            const bool integer = integerWidth(spelling) != 0;
            const bool special = !integer && (number == "Infinity" || number == "NaN");
            if (!special && kind != robix::TokenKind::IntegerLiteral && kind != robix::TokenKind::FloatingPointLiteral)
                throw std::runtime_error("expected a numeric literal");
            if (integer && kind != robix::TokenKind::IntegerLiteral) throw std::runtime_error("expected integer literal");
            if (!integer && robix::integerBase(number) != 10)
                throw std::runtime_error("expected a decimal floating-point literal");
            advance();
            expect(")");
            return parsedLiteral(spelling, number, negative, literalStart, literalEnd);
        }
        if (spelling == "True" || spelling == "False")
            return {"Bool", spelling == "True" ? "1" : "0"};
        if (spelling == "-" || (!spelling.empty() && rx_digit(spelling.front()))) {
            const bool negative = spelling == "-";
            const auto number = negative ? token : spelling;
            const auto finish = negative ? position : end;
            const auto kind = robix::lex(number, 0).kind;
            if (kind != robix::TokenKind::IntegerLiteral && kind != robix::TokenKind::FloatingPointLiteral)
                throw std::runtime_error("expected numeric literal after unary minus");
            if (negative) advance();
            const bool floating = kind == robix::TokenKind::FloatingPointLiteral;
            const auto target = floating ? (numericContext == "Float32" ? "Float32" : "Float64") :
                (integerWidth(numericContext) ? numericContext : "Int32");
            return parsedLiteral(target, number, negative, start, finish);
        }
        if (spelling == "(") {
            const auto outerArgument = std::exchange(constantGenericArgument, false);
            auto result = value(numericContext);
            constantGenericArgument = outerArgument;
            expect(")");
            return result;
        }
        if (spelling == "GroupLiveBytes" || spelling == "GroupReservedBytes") {
            expect("(");
            const auto binding = identifier();
            const auto* group = allocation(binding);
            if (!group || group->address.empty() || (group->kind != "group" && group->kind != "queue"))
                throw std::runtime_error("memory metrics require a live allocation group or queue");
            expect(")");
            const std::string service = spelling == "GroupLiveBytes" ?
                "@rx_mem_group_live_bytes" : "@rx_mem_group_reserved_bytes";
            declareMemoryService(service, "i64", "ptr");
            return {"UInt64", emit("call i64 " + service + "(ptr " + group->address + ")")};
        }
        if (spelling == "QueueOffer" || spelling == "QueueTake") {
            expect("(");
            const auto queue = handle(identifier(), "queue").address;
            if (spelling == "QueueOffer") {
                expect(",");
                const auto item = typedValue("Int32");
                expect(")");
                declareMemoryService("@rx_mem_queue_offer", "i1", "ptr, i32");
                return {"Bool", emit("call i1 @rx_mem_queue_offer(ptr " + queue + ", i32 " +
                                     item.operand + ")")};
            }
            expect(")");
            declareMemoryService("@rx_mem_queue_take", "i64", "ptr");
            const auto result = emit("call i64 @rx_mem_queue_take(ptr " + queue + ")");
            trapUnless(emit("icmp eq i64 " + result + ", 4294967296"), "queue");
            return {"Int32", emit("trunc i64 " + result + " to i32")};
        }
        if (spelling == "GroupAdd" || spelling == "GroupRead" || spelling == "GroupRemove" ||
            spelling == "ReadShared" || spelling == "WeakAlive") {
            expect("(");
            const bool group = spelling.rfind("Group", 0) == 0;
            const auto binding = identifier();
            const auto& item = handle(binding, group ? "group" : spelling == "WeakAlive" ? "weak" : "shared");
            const auto ticket = "$Ticket:" + item.address;
            std::string arguments = "ptr " + item.address;
            if (group) {
                expect(",");
                arguments += ", i32 " + typedValue(spelling == "GroupAdd" ? "Int32" : ticket).operand;
            }
            expect(")");
            const auto name = spelling == "GroupAdd" ? "@rx_mem_group_add" :
                              spelling == "GroupRead" ? "@rx_mem_group_read" :
                              spelling == "GroupRemove" ? "@rx_mem_group_remove" :
                              spelling == "WeakAlive" ? "@rx_mem_alive" : "@rx_mem_shared_value";
            const bool boolean = spelling == "WeakAlive" || spelling == "GroupRemove";
            const std::string layout = boolean ? "i1" : spelling == "GroupRead" ? "i64" : "i32";
            declareMemoryService(name, layout, group ? "ptr, i32" : "ptr");
            const auto result = emit("call " + layout + " " + name + "(" + arguments + ")");
            if (spelling == "GroupAdd") {
                trapUnless(emit("icmp eq i32 " + result + ", 0"), "capacity");
                return {ticket, result};
            }
            if (spelling == "GroupRead") {
                trapUnless(emit("icmp eq i64 " + result + ", 4294967296"), "ticket");
                return {"Int32", emit("trunc i64 " + result + " to i32")};
            }
            return {boolean ? "Bool" : "Int32", result};
        }
        if (spelling == "BufferRead") {
            expect("(");
            const auto address = bufferElement();
            expect(")");
            return loadValue("Int32", address);
        }
        if (spelling == "BorrowCell" || spelling == "MutBorrowCell") {
            expect("(");
            const auto name = identifier();
            const auto& item = liveAllocation(name);
            expect(")");
            const bool exclusive = spelling == "MutBorrowCell";
            checkCellBorrow(name, exclusive);
            return {exclusive ? "$MutRef:Int32" : "$Ref:Int32", item.address, "$cell:" + name};
        }
        if (spelling == "ReadCell") {
            expect("(");
            const auto name = identifier();
            const auto address = liveAllocation(name).address;
            checkCellBorrow(name, false);
            expect(")");
            return loadValue("Int32", address, 1);
        }
        if (allocation(spelling) && !locals.count(spelling))
            throw std::runtime_error("allocation '" + spelling + "' requires an explicit ownership operation");
        if (spelling == "Unsafe") {
            if (!loading.empty() || !packageScope.empty()) throw std::runtime_error("managed packages cannot use raw Unsafe operations");
            expect("(");
            if (token == "Asm") {
                auto result = inlineAssembly(statement);
                expect(")");
                return result;
            }
            static const std::set<std::string> raw = {"Offset", "AddressFrom", "AddressOf",
                "FunctionAddress", "BufferAddress", "InterruptAddress", "DmaTransfer", "CallNative", "DeviceLoad", "AtomicLoad", "AtomicAdd"};
            if (raw.count(token)) {
                auto result = rawExpression(token);
                expect(")");
                return result;
            }
            if (token == "Address") {
                advance();
                expect("(");
                const auto address = liveAllocation(identifier()).address;
                expect(")"); expect(")");
                return {"Ptr", address};
            }
            if (external.count(token)) {
                auto result = foreignCall(statement);
                expect(")");
                return result;
            }
            expect("Load");
            expect("(");
            auto address = typedValue("Ptr");
            expect(")");
            expect(")");
            return loadValue("Int32", address.operand, 1, robix::ir::Access::Volatile);
        }
        if (const auto local = locals.find(spelling); local != locals.end()) {
            checkBorrow(spelling);
            if (nullableType(local->second.type) && !local->second.currentType.empty() &&
                token != "?." && token != "??" && numericContext != local->second.type)
                return optionalPayload(local->second);
            return mutableSlots.count(spelling) ? loadValue(local->second.type, mutableSlots.at(spelling)) : local->second;
        }
        auto constant = constants.find(spelling);
        if (constant != constants.end()) return constant->second;
        if (buildingClass && !locals.count(spelling)) {
            const auto member = buildingClass->constants.find(spelling);
            if (member != buildingClass->constants.end()) return member->second.value;
        }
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
            throw robix::DiagnosticFailure(error("Call003", "No matching overload",
                                                "no exact overload of '" + spelling + "' matches argument types"));
        }
        auto fn = functions.find(spelling);
        if (fn != functions.end()) {
            if (assemblyOwnership.count(spelling) && assemblyOwnership.at(spelling) != "NoOwnership")
                throw std::runtime_error("assembly ownership callback requires a tracked Allocator");
            const bool requiresUnsafe = external.count(spelling) && !threadSafeExternals.count(spelling) && !trustedBootstrap;
            if ((requiresUnsafe || allocatorCallbacks.count(spelling)) && !unsafeForeignCall)
                throw std::runtime_error("native resource call '" + spelling + "' requires Unsafe");
            // The boundary covers the named call, so nested argument expressions
            // must each declare any unsafe foreign call they contain.
            unsafeForeignCall = false;
            if (infixFunctions.count(spelling)) throw std::runtime_error("expected infix use of " + spelling);
            const auto& signature = fn->second;
            if (constantContext && constantFunctions.count(spelling)) {
                return evaluateConstant(spelling, readArguments(signature));
            }
            if (token != "(" && token != "<") {
                if (external.count(spelling) || allocatorCallbacks.count(spelling) || callingConventions.count(spelling))
                    throw std::runtime_error("unsafe native function cannot become a safe callable");
                if (constantGenerics.count(spelling) || signature.parameters != std::vector<std::string>{"Int32"} ||
                    signature.result != "Int32")
                    throw std::runtime_error("expected unary Int32 function");
                return callable(spelling, "0", false);
            }
            const bool generic = genericFunctions.count(spelling);
            std::string concrete, constantArgument;
            if (constantGenerics.count(spelling)) {
                expect("<");
                const auto outerArgument = std::exchange(constantGenericArgument, true);
                const auto argument = typedValue("Int32");
                constantGenericArgument = outerArgument;
                if (argument.operand.find_first_not_of("-0123456789") != std::string::npos)
                    throw std::runtime_error("constant generic argument must be a compile-time Int32");
                constantArgument = "i32 " + argument.operand;
                expect(">");
            } else if (generic && token == "<") {
                advance();
                if (token == ">" && functionTypeDefaults.count(spelling)) concrete = functionTypeDefaults.at(spelling);
                else concrete = type();
                expect(">");
            }
            auto arguments = signature.variadic ? readVariadicArguments(signature) : readArguments(signature, generic ? &concrete : nullptr);
            if (generic) {
                if (concrete.empty() && functionTypeDefaults.count(spelling)) concrete = functionTypeDefaults.at(spelling);
                if (concrete.empty())
                    throw robix::DiagnosticFailure(error("Generic001", "Cannot infer type argument", "give an explicit type argument"));
                if (functionConstraints.count(spelling)) validateGeneric(functionConstraints.at(spelling), concrete);
            }
            std::string args = constantArgument;
            for (size_t i = 0; i < signature.parameters.size(); ++i) {
                if (!args.empty()) args += ", ";
                const auto& formal = signature.parameters[i];
                auto& arg = arguments[i];
                if (formal == "$T" && concrete != "$T") {
                    auto slot = reserveEntry(irType(concrete));
                    instructions += "  store " + irType(concrete) + " " + arg.operand + ", ptr " + slot + "\n";
                    arg.operand = slot;
                }
                args += irType(formal) + " " + arg.operand;
            }
            for (const auto& arg : arguments) {
                if (arg.type != "$OwnedCell") continue;
                auto& owner = liveAllocation(arg.borrowedFrom.substr(6));
                requireCurrentScope(owner);
                if (owner.address != arg.operand)
                    throw robix::DiagnosticFailure(error("Call001", "Ownership changed during argument evaluation", owner.name));
                unregisterCleanup(owner);
                owner.address.clear();
                owner.ownershipTrace.push_back({"Ownership transferred to " + spelling, sourceSpan()});
            }
            if (external.count(spelling)) directForeignCalls.insert(spelling);
            if (!signature.thrown.empty()) {
                if (signature.result == "Void" && !statement)
                    throw std::runtime_error("Void call requires statement position");
                return checkedCall(spelling, signature, args,
                    robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            }
            const auto call = "call " + (callingConventions.count(spelling) ? callingConventions.at(spelling) : "") + irType(signature.result) + " @" + symbol(spelling) + "(" + args + ")";
            if (signature.result == "Void" || signature.result == "Never") {
                if (!statement) throw std::runtime_error(signature.result + " call requires statement position");
                instructions += "  " + call + "\n";
                if (signature.result == "Never") instructions += "  unreachable\n";
                return {signature.result, ""};
            }
            auto result = emit(call);
            if (signature.result == "$T" && concrete != "$T")
                return loadValue(concrete, result);
            return {signature.result, result};
        }
        auto cls = classes.find(spelling);
        if (cls != classes.end()) {
            if (token == ".") {
                advance();
                const auto name = identifier();
                const auto constant = cls->second.constants.find(name);
                if (constant != cls->second.constants.end()) {
                    checkAccess(spelling, constant->second.access);
                    return constant->second.value;
                }
                const auto method = cls->second.methods.find(name);
                if (method == cls->second.methods.end() || !method->second.shared)
                    throw std::runtime_error("unknown static member '" + spelling + "." + name + "'");
                checkAccess(method->second.owner, method->second.access);
                const auto arguments = method->second.property ? std::vector<Value>{} : readArguments(method->second.signature);
                const auto& result = method->second.result;
                return {result, emit("call " + irType(result) + " @" + method->second.owner +
                                     "." + name + "(" + methodOperands(arguments) + ")")};
            }
            if (cls->second.abstract)
                throw std::runtime_error("cannot construct abstract class '" + spelling + "'");
            const auto layout = irType(spelling);
            if (cls->second.constructors.empty()) expect("(");
            auto object = constructorCall(spelling, cls->second);
            if (cls->second.constructors.empty()) expect(")");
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
        auto issue = error("Source001", "Unknown value", "unknown value '" + spelling + "'");
        issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
        throw robix::DiagnosticFailure(std::move(issue));
    }

    std::string thunkName(const std::string& concrete, const std::string& method) {
        return "@interface." + concrete + "." + method;
    }

    Value interfaceArgument(const std::string& contract) {
        return interfaceValue(concreteValue(value(), contract), contract);
    }

    Value interfaceValue(const Value& receiver, const std::string& contract) {
        if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before borrowing it");
        if (receiver.type == contract) return receiver;
        const auto inherited = interfaceParents.find(receiver.type);
        if (inherited != interfaceParents.end() && inherited->second.count(contract)) {
            const auto derived = irType(receiver.type), base = irType(contract);
            const auto context = emit("extractvalue " + derived + " " + receiver.operand + ", 0");
            auto projected = emit("insertvalue " + base + " poison, ptr " + context + ", 0");
            size_t index = 1;
            for (const auto& [name, member] : interfaces.at(contract)) {
                const auto& methods = interfaces.at(receiver.type);
                const auto prior = std::distance(methods.begin(), methods.find(name)) + 1;
                const auto method = emit("extractvalue " + derived + " " + receiver.operand + ", " + std::to_string(prior));
                projected = emit("insertvalue " + base + " " + projected + ", ptr " + method + ", " + std::to_string(index++));
            }
            return {contract, projected};
        }
        const auto cls = classes.find(receiver.type);
        if (cls == classes.end() || !cls->second.contracts.count(contract))
            throw std::runtime_error("expected implementation of " + contract + ", found " + receiver.type);
        const auto concrete = irType(receiver.type);
        const auto slot = reserveEntry(concrete);
        instructions += "  store " + concrete + " " + receiver.operand + ", ptr " + slot + "\n";
        const auto layout = irType(contract);
        auto view = emit("insertvalue " + layout + " poison, ptr " + slot + ", 0");
        size_t index = 1;
        for (const auto& entry : interfaces.at(contract))
            view = emit("insertvalue " + layout + " " + view + ", ptr " +
                        thunkName(receiver.type, entry.first) + ", " + std::to_string(index++));
        return {contract, view};
    }

    static bool textType(const std::string& type) {
        return type == "String" || type == "StringView";
    }

    void declareTextOperations() {
        if (textOperationsDeclared) return;
        textOperationsDeclared = true;
        definitions += R"(define internal i32 @robix.text.compare(ptr %left, ptr %right) {
entry:
  br label %read
read:
  %a = phi ptr [ %left, %entry ], [ %aNext, %next ]
  %b = phi ptr [ %right, %entry ], [ %bNext, %next ]
  %aByte = load i8, ptr %a
  %bByte = load i8, ptr %b
  %aValue = zext i8 %aByte to i32
  %bValue = zext i8 %bByte to i32
  %difference = sub i32 %aValue, %bValue
  %same = icmp eq i32 %difference, 0
  %present = icmp ne i8 %aByte, 0
  %continue = and i1 %same, %present
  br i1 %continue, label %next, label %done
next:
  %aNext = getelementptr i8, ptr %a, i32 1
  %bNext = getelementptr i8, ptr %b, i32 1
  br label %read
done:
  ret i32 %difference
}
define internal i64 @robix.text.hash(ptr %text) {
entry:
  br label %read
read:
  %cursor = phi ptr [ %text, %entry ], [ %next, %step ]
  %state = phi i64 [ 14695981039346656037, %entry ], [ %mixed, %step ]
  %byte = load i8, ptr %cursor
  %end = icmp eq i8 %byte, 0
  br i1 %end, label %done, label %step
step:
  %item = zext i8 %byte to i64
  %combined = xor i64 %state, %item
  %mixed = mul i64 %combined, 1099511628211
  %next = getelementptr i8, ptr %cursor, i32 1
  br label %read
done:
  ret i64 %state
}
)";
    }

    std::string textComparison(const Value& left, const Value& right) {
        declareTextOperations();
        return emit("call i32 @robix.text.compare(ptr " + left.operand + ", ptr " + right.operand + ")");
    }

    std::vector<Value> structuralFields(const Value& value) {
        std::vector<Value> fields;
        const auto layout = irType(value.type);
        auto field = [&](const std::string& type, size_t index) {
            fields.push_back({type, emit("extractvalue " + layout + " " + value.operand + ", " + std::to_string(index))});
        };
        if (const auto array = arrayTypes.find(value.type); array != arrayTypes.end()) {
            for (size_t index = 0; index < array->second.second; ++index) field(array->second.first, index);
        } else {
            const auto& declarations = classes.at(value.type).fields;
            for (size_t index = 0; index < declarations.size(); ++index)
                if (!declarations[index].padding) field(declarations[index].type, index);
        }
        return fields;
    }

    bool structuralType(const std::string& type) const {
        const auto cls = classes.find(type);
        return arrayTypes.count(type) || (cls != classes.end() && cls->second.structure);
    }

    std::string hashValue(const Value& subject) {
        if (structuralType(subject.type)) {
            std::string hash = "14695981039346656037";
            for (const auto& field : structuralFields(subject)) {
                const auto mixed = emit("xor i64 " + hash + ", " + hashValue(field));
                hash = emit("mul i64 " + mixed + ", 1099511628211");
            }
            return hash;
        }
        if (textType(subject.type)) {
            declareTextOperations();
            return emit("call i64 @robix.text.hash(ptr " + subject.operand + ")");
        }
        if (subject.type == "Ptr?" || exitCodeType(subject.type))
            return emit("ptrtoint ptr " + subject.operand + " to i64");
        auto layout = irType(subject.type);
        auto bits = subject.operand;
        if (floatType(subject.type)) {
            const auto zero = emit("fcmp oeq " + layout + " " + bits + ", 0.0");
            const auto target = subject.type == "Float32" ? "i32" : "i64";
            bits = emit("bitcast " + layout + " " + bits + " to " + target);
            layout = target;
            bits = emit("select i1 " + zero + ", " + layout + " 0, " + layout + " " + bits);
        } else if (!integerWidth(subject.type) && subject.type != "Bool" && subject.type != "Char" && !enums.count(subject.type)) {
            throw robix::DiagnosticFailure(error("Type002", "Hash is unavailable for this type", subject.type));
        }
        return layout == "i64" ? bits : emit("zext " + layout + " " + bits + " to i64");
    }

    Value equalValues(const Value& left, const Value& right) {
        if (textType(left.type) && textType(right.type))
            return {"Bool", emit("icmp eq i32 " + textComparison(left, right) + ", 0")};
        if (left.type != right.type) throw std::runtime_error("equality requires matching types");
        if (nullableType(left.type) && left.type != "Ptr?") {
            const auto a = optionalPresent(left), b = optionalPresent(right);
            const auto same = emit("icmp eq i1 " + a + ", " + b);
            const auto both = emit("and i1 " + a + ", " + b);
            const auto id = std::to_string(nextRegister++);
            const auto compare = "optionalCompare" + id, done = "optionalEqual" + id;
            const auto slot = reserveEntry("i1");
            storeValue({"Bool", same}, slot);
            instructions += "  br i1 " + both + ", label %" + compare + ", label %" + done + "\n" + compare + ":\n";
            storeValue(equalValues(optionalPayload(left), optionalPayload(right)), slot);
            instructions += "  br label %" + done + "\n" + done + ":\n";
            return loadValue("Bool", slot);
        }
        const auto layout = irType(left.type);
        if (structuralType(left.type)) {
            std::string equal = "1";
            const auto a = structuralFields(left), b = structuralFields(right);
            for (size_t index = 0; index < a.size(); ++index)
                equal = emit("and i1 " + equal + ", " + equalValues(a[index], b[index]).operand);
            return {"Bool", equal};
        }
        const bool floating = left.type == "Float32" || left.type == "Float64";
        if (!floating && !integerWidth(left.type) && left.type != "Bool" && !exitCodeType(left.type) &&
            left.type != "Char" && left.type != "Ptr?" && !enums.count(left.type))
            throw std::runtime_error("value equality is unavailable for " + left.type);
        return {"Bool", emit(std::string(floating ? "fcmp oeq " : "icmp eq ") + layout +
                             " " + left.operand + ", " + right.operand)};
    }

    std::string objectIdentity(const Value& object) {
        if (object.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
        const auto* cls = receiverClass(object.type);
        if (!cls || cls->structure)
            throw std::runtime_error("SameObject requires class instances");
        return emit("extractvalue " + irType(object.type) + " " + object.operand +
                    ", " + std::to_string(cls->fields.size()));
    }

    const Class* receiverClass(const std::string& name) const {
        if (buildingClass && memberOwner == name) return buildingClass;
        const auto found = classes.find(name);
        return found == classes.end() ? nullptr : &found->second;
    }

    bool allowsAccess(const std::string& owner, Access access) const {
        if (access == Access::Public || owner == memberOwner) return true;
        if (access == Access::Private) return false;
        if (access == Access::Internal) return !activePackage.empty() && owningPackage(owner) == activePackage;
        const auto* member = receiverClass(memberOwner);
        return member && (member->base == owner || baseOf(owner, member->base));
    }

    void checkAccess(const std::string& owner, Access access) {
        if (allowsAccess(owner, access)) return;
        const auto name = access == Access::Protected ? "protected" : access == Access::Internal ? "internal" : "private";
        throw robix::DiagnosticFailure(error("Modifier004", "Member access denied", std::string(name) + " member of '" + owner + "'"));
    }

    void checkFieldAccess(const std::string& receiver, const Field& field) {
        const auto& owner = field.owner.empty() ? receiver : field.owner;
        if (field.access == Access::Private && !allowsAccess(owner, field.access))
            throw robix::DiagnosticFailure(error("Modifier004", "Field access denied", "private field '" + field.name + "'"));
        checkAccess(owner, field.access);
    }

    std::string methodOperands(const std::vector<Value>& arguments, std::string operands = {}) {
        for (const auto& argument : arguments) {
            if (!operands.empty()) operands += ", ";
            operands += irType(argument.type) + " " + argument.operand;
        }
        return operands;
    }

    std::string asBase(const Value& receiver, const std::string& base) {
        if (receiver.type == base) return receiver.operand;
        std::string value = "poison";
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

    Value member(const std::string& numericContext = {}) {
        return memberTail(primary(false, numericContext));
    }

    Value safeMember(const Value& receiver, unsigned depth) {
        if (!nullableType(receiver.type))
            throw robix::DiagnosticFailure(error("Null001", "Safe member access requires a nullable receiver", receiver.type));
        if (depth >= 64)
            throw robix::DiagnosticFailure(error("Null001", "Safe access nesting limit", "safe access exceeds 64 nested selections"));
        const auto present = optionalPresent(receiver);
        const auto label = std::to_string(nextRegister++);
        const auto read = "optionalMember" + label, absent = "optionalAbsent" + label, done = "optionalEnd" + label;
        instructions += "  br i1 " + present + ", label %" + read + ", label %" + absent + "\n" + read + ":\n";
        token = ".";
        ++tokenStart;
        const ConditionalExpression branch(conditionalExpressionDepth);
        auto result = memberTail(optionalPayload(receiver), depth + 1);
        if (!nullableType(result.type)) result = optionalSome(result);
        const auto slot = reserveEntry(irType(result.type));
        storeValue(result, slot);
        instructions += "  br label %" + done + "\n" + absent + ":\n";
        storeValue(optionalNone(result.type), slot);
        instructions += "  br label %" + done + "\n" + done + ":\n";
        return loadValue(result.type, slot);
    }

    Value memberTail(Value receiver, unsigned depth = 0) {
        while (token == "." || token == "?." || token == "[" || (token == "(" &&
               (receiver.type == "$Unary" || classes.count(receiver.type) ||
                (isLet(receiver) && classes.count(receiver.currentType))))) {
            receiver = concreteValue(receiver, {}, false, true);
            if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
            if (token == "?.") return safeMember(receiver, depth);
            if (nullableType(receiver.type))
                throw robix::DiagnosticFailure(error("Null001", "Nullable receiver requires a presence check", "use ?. or Require before access"));
            if (token == "(" && receiver.type == "$Unary") {
                advance();
                const auto argument = typedValue("Int32");
                expect(")");
                const auto code = emit("extractvalue %callable " + receiver.operand + ", 0");
                const auto capture = emit("extractvalue %callable " + receiver.operand + ", 1");
                receiver = {"Int32", emit("call i32 " + code + "(i32 " + capture + ", i32 " + argument.operand + ")")};
                continue;
            }
            if (token == "[") {
                const auto array = arrayTypes.find(receiver.type);
                if (array == arrayTypes.end()) {
                    const auto* cls = receiverClass(receiver.type);
                    if (!cls || !cls->methods.count("At"))
                        throw robix::DiagnosticFailure(error("Expression002", "Invalid index receiver", "indexing requires an Array or a suitable At method"));
                    const auto& method = cls->methods.at("At");
                    if (method.shared || method.abstract || method.property || method.signature.parameters != std::vector<std::string>{"Int32"})
                        throw robix::DiagnosticFailure(error("Expression002", "Invalid indexer signature", "At must accept one Int32 index"));
                    checkAccess(method.owner, method.access);
                    advance();
                    const auto index = typedValue("Int32");
                    expect("]");
                    auto data = asBase(receiver, method.owner);
                    receiver = {method.result, emit("call " + irType(method.result) + " @" + method.owner +
                        ".At(" + irType(method.owner) + " " + data + ", i32 " + index.operand + ")")};
                    continue;
                }
                advance();
                const auto index = typedValue("Int32");
                expect("]");
                const auto& [element, length] = array->second;
                const auto layout = irType(receiver.type);
                if (literalOperand(index)) {
                    const auto offset = std::stoll(index.operand);
                    if (offset < 0 || static_cast<uint64_t>(offset) >= length)
                        throw robix::DiagnosticFailure(error("Expression002", "Array index out of bounds", index.operand));
                    receiver = {element, emit("extractvalue " + layout + " " + receiver.operand + ", " + index.operand)};
                } else {
                    trapUnless(emit("icmp uge i32 " + index.operand + ", " + std::to_string(length)), "bounds");
                    const auto slot = reserveEntry(layout);
                    storeValue(receiver, slot);
                    const auto address = emit("getelementptr " + layout + ", ptr " + slot + ", i32 0, i32 " + index.operand);
                    receiver = loadValue(element, address);
                }
                continue;
            }
            if (integerWidth(receiver.type) && token == ".") {
                advance();
                if (identifier() != "IsZero")
                    throw robix::DiagnosticFailure(error("Type004", "Unknown primitive member", "integer values expose IsZero()"));
                expect("("); expect(")");
                receiver = {"Bool", literalOperand(receiver) ? (receiver.operand == "0" ? "1" : "0") :
                    emit("icmp eq " + irType(receiver.type) + " " + receiver.operand + ", 0")};
                continue;
            }
            if (exitCodeType(receiver.type)) {
                advance();
                const auto field = identifier();
                const int index = field == "Code" ? 0 : field == "Name" ? 1 : field == "Message" ? 2 : -1;
                if (index < 0) throw std::runtime_error("ExitCode has Code, Name and Message fields");
                declareExitLayout();
                const auto address = emit("getelementptr %robix.exit, ptr " + receiver.operand +
                                          ", i32 0, i32 " + std::to_string(index));
                receiver = loadValue(index == 0 ? "UInt32" : "Ptr", address);
                continue;
            }
            const bool callable = token == "(";
            if (!callable) advance();
            const auto name = callable ? "Call" : identifier();
            if (interfaces.count(receiver.type)) {
                const auto& declarations = interfaces.at(receiver.type);
                const auto method = declarations.find(name);
                if (method == declarations.end()) throw std::runtime_error("unknown interface method '" + name + "'");
                const auto arguments = method->second.property ? std::vector<Value>{} : readArguments(method->second.signature);
                const auto layout = irType(receiver.type);
                const auto context = emit("extractvalue " + layout + " " + receiver.operand + ", 0");
                const auto index = std::distance(declarations.begin(), method) + 1;
                const auto target = emit("extractvalue " + layout + " " + receiver.operand + ", " +
                                         std::to_string(index));
                const auto& result = method->second.signature.result;
                receiver = {result, emit("call " + irType(result) + " " +
                                          target + "(" + methodOperands(arguments, "ptr " + context) + ")")};
                continue;
            }
            const auto* cls = receiverClass(receiver.type);
            if (!cls)
                throw std::runtime_error("unknown member '" + receiver.type + "." + name + "'");
            const auto method = cls->methods.find(name);
            if (method == cls->methods.end() && !callable && token != "(") {
                bool found = false;
                for (size_t index = 0; index < cls->fields.size(); ++index) {
                    const auto& field = cls->fields[index];
                    if (field.padding || field.name != name) continue;
                    checkFieldAccess(receiver.type, field);
                    if (!field.ownership.empty())
                        throw robix::DiagnosticFailure(error("Modifier004", "Resource field requires an ownership operation", field.name));
                    receiver = {field.type, emit("extractvalue " + irType(receiver.type) +
                                                 " " + receiver.operand + ", " + std::to_string(index))};
                    found = true;
                    break;
                }
                if (found) continue;
            }
            if (method == cls->methods.end() || method->second.shared || method->second.abstract)
                throw std::runtime_error("unknown method '" + receiver.type + "." + name + "'");
            const auto& declaration = method->second;
            checkAccess(declaration.owner, declaration.access);
            const auto arguments = declaration.property ? std::vector<Value>{} : readArguments(declaration.signature);
            const auto operand = asBase(receiver, declaration.owner);
            receiver = {declaration.result, emit("call " + irType(declaration.result) + " @" +
                        declaration.owner + "." + name + "(" +
                        methodOperands(arguments, irType(declaration.owner) + " " + operand) + ")")};
        }
        return receiver;
    }

    robix::Lexeme nextLexeme() const {
        auto next = robix::lex(source, position);
        while (next.trivia()) next = robix::lex(source, next.end);
        return next;
    }

    Value unary(const std::string& numericContext, unsigned depth = 0) {
        const auto op = token;
        if (op != "+" && op != "-" && op != "!" && op != "~") return member(numericContext);
        if (depth >= 64)
            throw robix::DiagnosticFailure(error("Expression001", "Unary nesting limit", "unary expressions exceed 64 levels"));
        if (op == "-") {
            const auto kind = nextLexeme().kind;
            if (kind == robix::TokenKind::IntegerLiteral || kind == robix::TokenKind::FloatingPointLiteral)
                return member(numericContext);
        }
        advance();
        auto operand = concreteValue(unary(numericContext, depth + 1));
        if (operand.freshOwner) throw std::runtime_error("bind the destructible operand before using it");
        if (op == "!" && operand.type == "Bool")
            return {"Bool", literalOperand(operand) ? (operand.operand == "0" ? "1" : "0") :
                            emit("xor i1 " + operand.operand + ", 1")};
        if (op == "~" && integerWidth(operand.type)) {
            if (literalOperand(operand)) {
                const auto width = integerWidth(operand.type);
                const auto mask = width == 64 ? UINT64_MAX : (uint64_t{1} << width) - 1;
                const auto bits = operand.operand.front() == '-' ?
                    uint64_t{0} - std::stoull(operand.operand.substr(1)) : std::stoull(operand.operand);
                const auto inverted = (~bits) & mask;
                const bool negative = operand.type.front() == 'I' && (inverted >> (width - 1));
                return {operand.type, negative ? "-" + std::to_string((bits & mask) + 1) : std::to_string(inverted)};
            }
            return {operand.type, emit("xor " + irType(operand.type) + " " + operand.operand + ", -1")};
        }
        if (op == "+" || op == "-") {
            if (integerWidth(operand.type)) {
                if (op == "+") return operand;
                const Value zero{operand.type, "0"};
                return literalOperand(operand) ? constantIntegerArithmetic("-", zero, operand) :
                                                 arithmetic("sub", zero, operand, "Checked");
            }
            if (operand.type == "Float32" || operand.type == "Float64") {
                if (op == "+") return operand;
                if (literalOperand(operand)) return floatingValue(operand.type, -constantFloat(operand));
                return {operand.type, emit("fneg " + irType(operand.type) + " " + operand.operand)};
            }
        }
        throw robix::DiagnosticFailure(error("Expression001", "Invalid unary operand", op + " cannot be applied to " + operand.type));
    }

    Value shortCircuit(const std::string& op, Value lhs, unsigned rightPrecedence) {
        if (constantContext || constantBody)
            throw robix::DiagnosticFailure(error("Binding004", "Invalid constant expression", "use & or | on compile-time Bool operands"));
        lhs = concreteValue(std::move(lhs), "Bool");
        if (lhs.type != "Bool")
            throw robix::DiagnosticFailure(error("Expression001", "Invalid logical operand", op + " requires Bool operands"));
        const auto slot = reserveEntry("i1");
        storeValue(lhs, slot);
        const auto label = std::to_string(nextRegister++);
        const auto right = "logicalRight" + label, done = "logicalDone" + label;
        instructions += "  br i1 " + lhs.operand + ", label %" + (op == "&&" ? right : done) +
                        ", label %" + (op == "&&" ? done : right) + "\n" + right + ":\n";
        advance();
        const ConditionalExpression branch(conditionalExpressionDepth);
        const auto rhs = concreteValue(value("Bool", rightPrecedence), "Bool");
        if (rhs.type != "Bool")
            throw robix::DiagnosticFailure(error("Expression001", "Invalid logical operand", "expected Bool"));
        storeValue(rhs, slot);
        instructions += "  br label %" + done + "\n" + done + ":\n";
        return loadValue("Bool", slot);
    }

    Value coalesce(Value lhs, unsigned precedence) {
        if (!nullableType(lhs.type))
            throw robix::DiagnosticFailure(error("Null001", "Invalid coalescing operand", "left operand must be nullable"));
        const auto inner = lhs.type.substr(0, lhs.type.size() - 1);
        const auto present = optionalPresent(lhs);
        const auto label = std::to_string(nextRegister++);
        const auto right = "coalesceRight" + label, keep = "coalesceKeep" + label, done = "coalesceDone" + label;
        instructions += "  br i1 " + present + ", label %" + keep + ", label %" + right + "\n" + right + ":\n";
        const ConditionalExpression branch(conditionalExpressionDepth);
        auto rhs = concreteValue(value(inner, precedence));
        if (rhs.operand == "null") rhs = optionalNone(lhs.type);
        if (rhs.type != inner && rhs.type != lhs.type)
            throw robix::DiagnosticFailure(error("Null001", "Invalid coalescing fallback", "expected " + inner + " or " + lhs.type));
        const auto slot = reserveEntry(irType(rhs.type));
        storeValue(rhs, slot);
        instructions += "  br label %" + done + "\n" + keep + ":\n";
        storeValue(rhs.type == inner ? optionalPayload(lhs) : lhs, slot);
        instructions += "  br label %" + done + "\n" + done + ":\n";
        return loadValue(rhs.type, slot);
    }

    static bool comparisonOperator(const std::string& op) {
        return op == "<" || op == ">" || op == "<=" || op == ">=" || op == "==" || op == "!=";
    }

    static bool floatType(const std::string& type) {
        return type == "Float32" || type == "Float64";
    }

    static uint64_t integerMask(unsigned width) {
        return width == 64 ? UINT64_MAX : (uint64_t{1} << width) - 1;
    }

    static uint64_t integerBits(const Value& value) {
        return value.operand.front() == '-' ? uint64_t{0} - std::stoull(value.operand.substr(1)) :
                                               std::stoull(value.operand);
    }

    static Value bitPattern(const std::string& type, uint64_t bits) {
        const auto width = integerWidth(type);
        const auto mask = integerMask(width);
        bits &= mask;
        if (type.front() != 'I' || !(bits >> (width - 1))) return {type, std::to_string(bits)};
        return {type, "-" + std::to_string(((~bits) & mask) + 1)};
    }

    Value integerDivision(const std::string& op, const Value& left, const Value& right) {
        const auto fail = [&](const char* reason) {
            throw robix::DiagnosticFailure(error("Numeric004", "Invalid integer division", reason));
        };
        const bool sign = left.type.front() == 'I';
        const auto width = integerWidth(left.type);
        if (literalOperand(right) && right.operand == "0") fail("integer division or remainder by zero");
        if (literalOperand(left) && literalOperand(right)) {
            if (!sign) {
                const auto a = integerBits(left), b = integerBits(right);
                return {left.type, std::to_string(op == "/" ? a / b : a % b)};
            }
            const auto a = std::stoll(left.operand), b = std::stoll(right.operand);
            const int64_t minimum = width == 64 ? INT64_MIN : -(int64_t{1} << (width - 1));
            if (a == minimum && b == -1) {
                if (op == "/") fail("signed integer division overflows");
                return {left.type, "0"};
            }
            return {left.type, std::to_string(op == "/" ? a / b : a % b)};
        }
        const auto ir = irType(left.type);
        trapUnless(emit("icmp eq " + ir + " " + right.operand + ", 0"), "division");
        if (sign && op == "%") {
            const auto negativeOne = emit("icmp eq " + ir + " " + right.operand + ", -1");
            const auto divisor = emit("select i1 " + negativeOne + ", " + ir + " 1, " + ir + " " + right.operand);
            return {left.type, emit("srem " + ir + " " + left.operand + ", " + divisor)};
        }
        if (sign) {
            const auto minimum = "-" + std::to_string(uint64_t{1} << (width - 1));
            const auto lowest = emit("icmp eq " + ir + " " + left.operand + ", " + minimum);
            const auto negativeOne = emit("icmp eq " + ir + " " + right.operand + ", -1");
            trapUnless(emit("and i1 " + lowest + ", " + negativeOne), "overflow");
        }
        const auto opcode = sign ? "sdiv" : op == "/" ? "udiv" : "urem";
        return {left.type, emit(std::string(opcode) + " " + ir + " " + left.operand + ", " + right.operand)};
    }

    Value shiftInteger(const std::string& op, const Value& left, const Value& right) {
        const auto width = integerWidth(left.type);
        const bool constant = literalOperand(right);
        const auto count = constant ? integerBits(right) : 0;
        if (constant && count >= width)
            throw robix::DiagnosticFailure(error("Numeric005", "Invalid shift count",
                                                "shift count must be between zero and the operand width minus one"));
        if (constant && literalOperand(left)) {
            const auto bits = integerBits(left) & integerMask(width);
            if (op == "<<") return bitPattern(left.type, bits << count);
            auto shifted = bits >> count;
            if (count && left.type.front() == 'I' && (bits >> (width - 1)))
                shifted |= integerMask(width) ^ integerMask(width - static_cast<unsigned>(count));
            return bitPattern(left.type, shifted);
        }
        const auto ir = irType(left.type);
        if (!constant) trapUnless(emit("icmp uge " + ir + " " + right.operand + ", " + std::to_string(width)), "shift");
        const auto code = op == "<<" ? "shl" : left.type.front() == 'I' ? "ashr" : "lshr";
        return {left.type, emit(std::string(code) + " " + ir + " " + left.operand + ", " + right.operand)};
    }

    Value orderComparison(const std::string& op, const Value& left, const Value& right) {
        if (textType(left.type) && textType(right.type)) {
            const auto predicate = op == "<" ? "slt" : op == ">" ? "sgt" : op == "<=" ? "sle" : "sge";
            return {"Bool", emit(std::string("icmp ") + predicate + " i32 " + textComparison(left, right) + ", 0")};
        }
        if (left.type != right.type || (!integerWidth(left.type) && !floatType(left.type) && left.type != "Char"))
            throw robix::DiagnosticFailure(error("Expression001", "Invalid comparison operands", "ordered comparison requires matching numeric or Char types"));
        const bool floating = floatType(left.type);
        const bool signedInteger = integerWidth(left.type) && left.type.front() == 'I';
        if (literalOperand(left) && literalOperand(right)) {
            const auto compare = [&](auto a, auto b) {
                return op == "<" ? a < b : op == ">" ? a > b : op == "<=" ? a <= b : a >= b;
            };
            const bool result = floating ? compare(constantFloat(left), constantFloat(right)) :
                signedInteger ? compare(std::stoll(left.operand), std::stoll(right.operand)) :
                                compare(integerBits(left), integerBits(right));
            return {"Bool", result ? "1" : "0"};
        }
        const auto predicate = op == "<" ? "lt" : op == ">" ? "gt" : op == "<=" ? "le" : "ge";
        return {"Bool", emit(std::string(floating ? "fcmp o" : signedInteger ? "icmp s" : "icmp u") +
            predicate + " " + irType(left.type) + " " + left.operand + ", " + right.operand)};
    }

    Value castOrTest(const std::string& op, Value operand) {
        if (operand.freshOwner)
            throw robix::DiagnosticFailure(error("Conversion001", "Cannot convert an unbound owner", "bind the object before using it as an operand"));
        advance();
        const auto target = type(false, true, op == "Is");
        if (op == "Is") {
            if (isLet(operand))
                return {"Bool", letTypeTest(operand, target, "eq"), {}, false, {}, operand.operand, target};
            if (nullableType(operand.type) && operand.type == target + "?")
                return {"Bool", optionalPresent(operand), {}, false, {}, operand.operand, target};
            const auto cls = classes.find(operand.type);
            const auto inherited = interfaceParents.find(operand.type);
            const bool matches = operand.type == target || baseOf(target, operand.type) ||
                                 (cls != classes.end() && cls->second.contracts.count(target)) ||
                                 (inherited != interfaceParents.end() && inherited->second.count(target));
            return {"Bool", matches ? "1" : "0"};
        }
        if (isLet(operand)) return concreteValue(operand, target, true);
        if (operand.type == target) return operand;
        if (integerWidth(operand.type) && integerWidth(target)) {
            if (literalOperand(operand)) {
                const bool negative = operand.operand.front() == '-';
                try {
                    return integerLiteral(target, negative ? operand.operand.substr(1) : operand.operand, negative);
                } catch (const std::runtime_error&) {
                    throw robix::DiagnosticFailure(error("Conversion001", "Integer conversion out of range", operand.type + " cannot represent this value as " + target));
                }
            }
            const bool sourceSigned = operand.type.front() == 'I';
            const bool targetSigned = target.front() == 'I';
            const auto width = integerWidth(target);
            const auto destination = irType(target);
            const auto wide = emit(std::string(sourceSigned ? "sext " : "zext ") + irType(operand.type) +
                                   " " + operand.operand + " to i128");
            const auto min = targetSigned ? "-" + std::to_string(uint64_t{1} << (width - 1)) : "0";
            const auto max = std::to_string(targetSigned ? (uint64_t{1} << (width - 1)) - 1 : integerMask(width));
            const auto below = emit("icmp slt i128 " + wide + ", " + min);
            const auto above = emit("icmp sgt i128 " + wide + ", " + max);
            trapUnless(emit("or i1 " + below + ", " + above), "conversion");
            return {target, emit("trunc i128 " + wide + " to " + destination)};
        }
        if (floatType(operand.type) && floatType(target)) {
            if (literalOperand(operand)) {
                const auto value = constantFloat(operand);
                return floatingValue(target, target == "Float32" ? static_cast<float>(value) : value);
            }
            const auto opcode = target == "Float64" ? "fpext float " : "fptrunc double ";
            return {target, emit(std::string(opcode) + operand.operand + " to " + irType(target))};
        }
        if (nullableType(target) && operand.operand == "null") return optionalNone(target);
        if (nullableType(target) && target == operand.type + "?") return optionalSome(operand);
        if (nullableType(operand.type) && operand.type == target + "?") {
            if (operand.operand == "null")
                throw robix::DiagnosticFailure(error("Conversion001", "Invalid null conversion", "Null cannot become a non-null Ptr"));
            return requirePresent(operand);
        }
        if (operand.type == "String" && target == "StringView") return {target, operand.operand};
        if (interfaces.count(target) && classes.count(operand.type) && classes.at(operand.type).contracts.count(target))
            return interfaceValue(operand, target);
        if (interfaceParents.count(operand.type) && interfaceParents.at(operand.type).count(target))
            return interfaceValue(operand, target);
        if (baseOf(target, operand.type)) {
            if (operand.freshOwner || classes.at(operand.type).destructor)
                throw robix::DiagnosticFailure(error("Conversion001", "Invalid owning base projection", "an owning class cannot be projected to its base"));
            return {target, asBase(operand, target)};
        }
        throw robix::DiagnosticFailure(error("Conversion001", "Invalid conversion", operand.type + " cannot be converted to " + target));
    }

    bool baseOf(const std::string& target, std::string derived) const {
        while (classes.count(derived)) {
            derived = classes.at(derived).base;
            if (derived.empty()) break;
            if (derived == target) return true;
        }
        return false;
    }

    Value value(const std::string& numericContext = {}, unsigned minimum = 0, bool withinComparison = false) {
        if (expressionDepth >= 128)
            throw robix::DiagnosticFailure(error("Expression001", "Expression nesting limit", "expressions exceed 128 levels"));
        struct ExpressionDepth {
            size_t& value;
            explicit ExpressionDepth(size_t& depth) : value(depth) { ++value; }
            ~ExpressionDepth() { --value; }
        } nesting(expressionDepth);
        auto lhs = unary(numericContext);
        struct Operator {
            unsigned precedence;
            const char* opcode;
        };
        static const std::map<std::string, Operator> operations = {
            {"??", {1, ""}}, {"||", {2, ""}}, {"&&", {3, ""}}, {"|", {4, "or"}},
            {"^", {5, "xor"}}, {"&", {6, "and"}}, {"==", {7, ""}}, {"!=", {7, ""}},
            {"<", {8, ""}}, {">", {8, ""}}, {"<=", {8, ""}}, {">=", {8, ""}},
            {"<<", {9, ""}}, {">>", {9, ""}}, {"+", {10, "add"}}, {"-", {10, "sub"}},
            {"*", {11, "mul"}}, {"/", {11, "div"}}, {"%", {11, "rem"}},
            {"Is", {12, ""}}, {"As", {12, ""}}
        };
        bool compared = false;
        for (;;) {
            auto op = token;
            if (op == ">" && constantGenericArgument) break;
            if ((op == "<" || op == ">") && position < source.size() && source[position] == op.front()) {
                if (position + 1 < source.size() && source[position + 1] == '=')
                    throw robix::DiagnosticFailure(error("Expression001", "Unsupported shift assignment", "use an explicit shift followed by assignment"));
                op += op;
            }
            const auto key = constantContext || constantBody ? std::string{} : syntaxKey(op);
            const bool infix = infixFunctions.count(key);
            const auto builtin = operations.find(op);
            const unsigned precedence = infix ? 9 : builtin == operations.end() ? 0 : builtin->second.precedence;
            if (!precedence || precedence < minimum) break;
            if (comparisonOperator(op)) {
                if (compared || withinComparison)
                    throw robix::DiagnosticFailure(error("Expression001", "Chained comparisons require parentheses",
                                                        "compare values separately and combine the resulting predicates"));
                compared = true;
            }
            if (op == "Is" || op == "As") {
                lhs = castOrTest(op, std::move(lhs));
                continue;
            }
            if (op == "&&" || op == "||") {
                lhs = shortCircuit(op, std::move(lhs), precedence + 1);
                continue;
            }
            if (op == "??") {
                advance();
                lhs = coalesce(std::move(lhs), precedence);
                continue;
            }
            if (op == "<<" || op == ">>") advance();
            const auto operatorSite = infix ? sourceSpan() : robix::SourceSpan{};
            auto readRight = [&] {
                advance();
                return value(numericContext, precedence + 1, withinComparison || comparisonOperator(op));
            };
            auto rhs = infix ?
                expandSyntax(key, op, readRight) : readRight();
            lhs.narrowedBinding.clear();
            lhs.narrowedType.clear();
            if (op == "+" && lhs.type == rhs.type && (lhs.type == "Ptr" || lhs.type == "String")) {
                const auto left = literalBytes.find(lhs.operand), right = literalBytes.find(rhs.operand);
                if (left == literalBytes.end() || right == literalBytes.end())
                    throw std::runtime_error("string concatenation requires compile-time string literals");
                lhs = stringConstant(left->second + right->second, lhs.type);
                continue;
            }
            if (infix) {
                const auto& sig = functions.at(key);
                lhs = concreteValue(lhs, sig.parameters[0]);
                rhs = concreteValue(rhs, sig.parameters[1]);
                if (lhs.type != sig.parameters[0] || rhs.type != sig.parameters[1]) {
                    auto issue = error("Type002", "Operator type mismatch", "operand type mismatch for " + op);
                    issue.expected = sig.parameters[0] + ", " + sig.parameters[1];
                    issue.actual = lhs.type + ", " + rhs.type;
                    issue.span = operatorSite;
                    if (syntaxOrigins.count(key))
                        issue.related.push_back({"Package operator declared here", syntaxOrigins.at(key)});
                    throw robix::DiagnosticFailure(std::move(issue));
                }
                lhs = {sig.result, emit("call " + irType(sig.result) + " @" + symbol(key) + "(" +
                                        irType(lhs.type) + " " + lhs.operand + ", " +
                                        irType(rhs.type) + " " + rhs.operand + ")")};
                continue;
            }
            lhs = concreteValue(lhs, isLet(rhs) ? rhs.currentType : rhs.type);
            rhs = concreteValue(rhs, lhs.type);
            if (op == "<" || op == ">" || op == "<=" || op == ">=") {
                lhs = orderComparison(op, lhs, rhs);
                continue;
            }
            if (op == "==" || op == "!=") {
                if (nullableType(lhs.type) && nullableType(rhs.type) &&
                    (lhs.operand == "null" || rhs.operand == "null")) {
                    const auto& optional = lhs.operand == "null" ? rhs : lhs;
                    auto present = optionalPresent(optional);
                    if (op == "==") present = emit("xor i1 " + present + ", true");
                    lhs = {"Bool", present, {}, false, {}, op == "!=" ? optional.operand : "",
                           optional.type.substr(0, optional.type.size() - 1)};
                    continue;
                }
                if (constantContext && lhs.type == rhs.type && constantScalar(lhs.type) &&
                    literalOperand(lhs) && literalOperand(rhs)) {
                    const bool same = lhs.type == "Float32" || lhs.type == "Float64" ?
                        constantFloat(lhs) == constantFloat(rhs) : lhs.operand == rhs.operand;
                    lhs = {"Bool", same == (op == "==") ? "1" : "0"};
                    continue;
                }
                lhs = equalValues(lhs, rhs);
                if (op == "!=") lhs.operand = emit("xor i1 " + lhs.operand + ", 1");
                continue;
            }
            const auto opcode = builtin->second.opcode;
            if (floatType(lhs.type) && lhs.type == rhs.type && *opcode &&
                (op == "+" || op == "-" || op == "*" || op == "/" || op == "%")) {
                if (constantContext && literalOperand(lhs) && literalOperand(rhs)) {
                    const double a = constantFloat(lhs), b = constantFloat(rhs);
                    const auto evaluate = [&](auto left, auto right) {
                        return op == "+" ? left + right : op == "-" ? left - right :
                               op == "*" ? left * right : op == "/" ? left / right : std::fmod(left, right);
                    };
                    lhs = floatingValue(lhs.type, lhs.type == "Float32" ?
                        evaluate(static_cast<float>(a), static_cast<float>(b)) : evaluate(a, b));
                    continue;
                }
                lhs.operand = emit(std::string("f") + opcode + " " + irType(lhs.type) +
                                   " " + lhs.operand + ", " + rhs.operand);
                continue;
            }
            const bool logical = op == "&" || op == "|" || op == "^";
            if (lhs.type != rhs.type || (!integerWidth(lhs.type) && !(logical && lhs.type == "Bool")))
                throw std::runtime_error("invalid operands for " + op);
            if (op == "/" || op == "%") { lhs = integerDivision(op, lhs, rhs); continue; }
            if (op == "<<" || op == ">>") { lhs = shiftInteger(op, lhs, rhs); continue; }
            if (!logical) {
                if (lhs.operand.find_first_not_of("-0123456789") == std::string::npos &&
                    rhs.operand.find_first_not_of("-0123456789") == std::string::npos) {
                    lhs = constantIntegerArithmetic(op, lhs, rhs);
                } else lhs = arithmetic(opcode, lhs, rhs, "Checked");
                continue;
            }
            if (literalOperand(lhs) && literalOperand(rhs)) {
                const auto left = integerBits(lhs), right = integerBits(rhs);
                const auto bits = op == "&" ? (left & right) : op == "|" ? (left | right) : (left ^ right);
                lhs = lhs.type == "Bool" ? Value{"Bool", bits ? "1" : "0"} : bitPattern(lhs.type, bits);
            } else {
                lhs.operand = emit(std::string(opcode) + " " + irType(lhs.type) + " " +
                                   lhs.operand + ", " + rhs.operand);
            }
        }
        return lhs;
    }

    Value typedValue(const std::string& required) {
        const auto start = tokenStart, end = position;
        const auto spelling = token;
        auto result = concreteValue(value(required), required);
        if (nullableType(required) && result.operand == "null" && result.type != required)
            return optionalNone(required);
        if (result.freshOwner) throw std::runtime_error("destructible objects require an inferred local owner");
        if (result.type != required) {
            auto issue = error("Type001", "Type mismatch", "expected " + required + ", found " + result.type);
            issue.expected = required;
            issue.actual = result.type;
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            const auto key = syntaxKey(spelling);
            if (expressionSyntax.count(key) && syntaxOrigins.count(key))
                issue.related.push_back({"Package syntax " + spelling + " declared here", syntaxOrigins.at(key)});
            throw robix::DiagnosticFailure(std::move(issue));
        }
        return result;
    }

    std::string identifier() {
        const auto name = token;
        if (name.empty() || !rx_ident_start(name.front()))
            throw robix::DiagnosticFailure(error("Name001", "Invalid identifier", "expected an ASCII identifier"));
        if (name == "_" || rx_reserved_word(name.c_str())) {
            auto issue = name == "_" ? error("Name003", "Invalid identifier", "standalone '_' is reserved and does not discard a value") :
                error("Name002", "Reserved identifier", "reserved keyword '" + name + "'");
            issue.suggestion = "Use a descriptive identifier that is not reserved.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        advance();
        return name;
    }

    std::string dottedName() {
        auto name = identifier();
        while (token == ".") {
            advance();
            name += "." + identifier();
        }
        return name;
    }

    std::string declarationName(const std::string& leaf) const {
        if (packageScope.empty()) return leaf;
        if (rx_kernel_primitive(leaf.c_str()) || leaf == "ExitCode")
            throw std::runtime_error("package declarations cannot redefine kernel name " + leaf);
        return packageScope + "." + leaf;
    }

    bool declaredPackageName(const std::string& name) const {
        return functions.count(name) || classes.count(name) || enums.count(name) || interfaces.count(name) ||
               constants.count(name) || typeTemplates.count(name) || typeAliases.count(name) || overloads.count(name) ||
               (coreImported && name == "Robix.Core.ExitCode");
    }

    std::string owningPackage(const std::string& name) const {
        for (auto current = name; !current.empty();) {
            if (packageVersions.count(current)) return current;
            const auto dot = current.rfind('.');
            if (dot == std::string::npos) break;
            current.resize(dot);
        }
        return {};
    }

    std::string importOwner() const {
        if (!activePackage.empty()) return activePackage;
        if (!legacyPackage.empty()) return legacyPackage;
        return readingTestSubject ? "<test-subject>" : "";
    }

    const ImportScope& importScope() const {
        static const ImportScope empty;
        const auto found = imports.find(importOwner());
        return found == imports.end() ? empty : found->second;
    }

    void checkPackageVisibility(const std::string& owner) const {
        if (owner == activePackage || importScope().packages.count(owner)) return;
        throw robix::DiagnosticFailure(error("Package012", "Package is outside the import scope",
            owner.empty() ? "managed packages cannot reference declarations outside managed packages" :
                            "source must import its qualified dependencies explicitly: " + owner));
    }

    bool exportedPackageName(const std::string& owner, const std::string& name) const {
        return declaredPackageName(name) && owningPackage(name) == owner && !privateNames.count(name) &&
               !infixFunctions.count(name);
    }

    std::string importedName(const std::string& leaf) const {
        const auto& scope = importScope();
        std::set<std::string> candidates;
        const auto selected = scope.selected.find(leaf);
        if (selected != scope.selected.end()) candidates = selected->second;
        for (const auto& owner : scope.wildcards) {
            const auto name = owner + "." + leaf;
            if (exportedPackageName(owner, name)) candidates.insert(name);
        }
        if (candidates.size() > 1) {
            std::string choices;
            for (const auto& name : candidates) choices += (choices.empty() ? "" : ", ") + name;
            throw robix::DiagnosticFailure(error("Package011", "Ambiguous imported symbol",
                                                "'" + leaf + "' could name " + choices));
        }
        return candidates.empty() ? leaf : *candidates.begin();
    }

    std::string referenceName(std::string name) {
        const auto original = name;
        for (auto scope = packageScope; !scope.empty();) {
            const auto candidate = scope + "." + name;
            if (declaredPackageName(candidate) || (token == "." && packagePrefixes.count(candidate))) {
                name = candidate;
                break;
            }
            if (scope == activePackage) break;
            const auto dot = scope.rfind('.');
            if (dot == std::string::npos) break;
            scope.resize(dot);
        }
        std::string aliasOwner;
        bool selected = false;
        if (name == original && !declaredPackageName(name) && !rx_kernel_primitive(name.c_str())) {
            const auto& aliases = importScope().aliases;
            const auto alias = aliases.find(name);
            if (token == "." && alias != aliases.end()) {
                name = aliasOwner = alias->second;
            } else if (token != "." || !packagePrefixes.count(name)) {
                name = importedName(name);
                selected = name != original;
            }
        }
        while (token == "." && packagePrefixes.count(name)) {
            advance();
            name += "." + identifier();
        }
        if (declaredPackageName(name) && original.find('.') == std::string::npos) {
            const auto owner = owningPackage(name);
            if (!owner.empty() || !activePackage.empty()) checkPackageVisibility(owner);
            if (!owner.empty() && owner != activePackage && (privateNames.count(name) ||
                (!selected && aliasOwner != owner && !importScope().qualified.count(owner))))
                throw robix::DiagnosticFailure(error("Package012", "Package symbol is outside the import scope", name));
        }
        if (coreImported && name == "Robix.Core.ExitCode") {
            return "ExitCode";
        }
        if (coreImported && name == "ExitCode" && activePackage != "Robix.Core" &&
            !importScope().qualified.count("Robix.Core") && exitCatalogs.empty())
            throw robix::DiagnosticFailure(error("Package012", "Package symbol is outside the import scope", "Robix.Core.ExitCode"));
        return name;
    }

    bool callAtCursor(const std::string& result) {
        if (token.empty() || !rx_letter(token.front()) || locals.count(token)) return false;
        if (packageScope.empty() && !packagePrefixes.count(token) && !importScope().aliases.count(token) &&
            !importScope().selected.count(token) && importScope().wildcards.empty())
            return functions.count(token) && functions.at(token).result == result;
        const auto first = token;
        const auto start = tokenStart, end = position;
        advance();
        const auto name = referenceName(first);
        token = first;
        tokenStart = start;
        position = end;
        return functions.count(name) && functions.at(name).result == result;
    }

    bool voidCallAtCursor() {
        return callAtCursor("Void");
    }

    std::string packageLinkage() const {
        return !packageScope.empty() && owningPackage(packageScope) != standalonePackage ? "internal " : "";
    }

    void enumDeclaration() {
        expect("Enum");
        const auto name = declarationName(identifier());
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
        const auto name = instance.empty() ? declarationName(declared) : instance;
        if (instance.empty() && token == "<") {
            if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");
            rememberTemplate(name, start, tokenStart, true);
            return;
        }
        if (unavailable(name)) throw std::runtime_error("unavailable interface name '" + name + "'");
        auto& methods = interfaces[name];
        auto& ancestors = interfaceParents[name];
        if (token == ":") {
            advance();
            for (;;) {
                auto parent = resolveTypeAlias(referenceName(identifier()));
                if (typeTemplates.count(parent)) parent = specialize(parent);
                if (parent == name || !interfaces.count(parent) || !ancestors.insert(parent).second)
                    throw robix::DiagnosticFailure(error("Interface001", "Invalid parent interface", parent));
                if (interfaceParents.count(parent))
                    ancestors.insert(interfaceParents.at(parent).begin(), interfaceParents.at(parent).end());
                for (const auto& [member, declaration] : interfaces.at(parent)) {
                    const auto [entry, inserted] = methods.emplace(member, declaration);
                    if (!inserted && (entry->second.property != declaration.property ||
                        entry->second.signature.result != declaration.signature.result ||
                        entry->second.signature.parameters != declaration.signature.parameters ||
                        entry->second.signature.names != declaration.signature.names))
                        throw robix::DiagnosticFailure(error("Interface001", "Conflicting inherited contract", member));
                }
                if (token != ",") break;
                advance();
            }
        }
        expect("{");
        while (token != "}") {
            if (token == "Public") advance();
            const bool property = token == "Property";
            expect(property ? "Property" : "Function");
            const auto method = identifier();
            Signature signature;
            if (!property) {
                expect("(");
                while (token != ")") {
                    const auto arg = identifier();
                    if (std::find(signature.names.begin(), signature.names.end(), arg) != signature.names.end())
                        throw robix::DiagnosticFailure(error("Interface001", "Duplicate interface parameter", arg));
                    expect(":");
                    signature.names.push_back(arg);
                    signature.parameters.push_back(type());
                    if (token == ")") break;
                    expect(",");
                    if (token == ")") throw robix::DiagnosticFailure(error("Interface001", "Missing interface parameter", method));
                }
                expect(")");
            }
            if (!property && token == "->") advance();
            else expect(":");
            signature.result = type();
            if (!methods.emplace(method, InterfaceMember{std::move(signature), property}).second)
                throw std::runtime_error("duplicate interface method '" + method + "'");
            expect(";");
        }
        expect("}");
        std::string layout = "ptr";
        for (size_t index = 0; index < methods.size(); ++index) layout += ", ptr";
        definitions += irType(name) + " = type { " + layout + " }\n";
    }

    void bindMemberFields(const std::string& name, const Class& cls, size_t inheritedFields,
                          bool destructor) {
        for (size_t index = 0; index < cls.fields.size(); ++index) {
            const auto& field = cls.fields[index];
            if (field.padding || (index < inheritedFields && !allowsAccess(field.owner, field.access))) continue;
            const auto operand = emit("extractvalue " + irType(name) + " %self, " + std::to_string(index));
            if (field.ownership.empty()) {
                locals.emplace(field.name, Value{field.type, operand});
            } else {
                trackAllocation({field.name, operand, destructor && field.ownership == "Manual",
                                       {}, "@free", destructor ? "cell" : "field"});
            }
        }
    }

    std::string lifecycleDeclaration(const std::string& name, Class& cls, size_t inheritedFields) {
        const bool constructor = token == "Constructor";
        const auto site = runtimeDiagnostics ? sourceSpan() : robix::SourceSpan{};
        advance();
        if (cls.abstract || (cls.structure && !constructor))
            throw std::runtime_error("destructors require a concrete class and constructors require a concrete aggregate");
        if (!constructor && std::exchange(cls.destructor, true))
            throw std::runtime_error("duplicate lifecycle member");
        expect("(");
        std::string arguments;
        Signature signature;
        const auto overloadIndex = cls.constructors.size();
        if (constructor) {
            while (token != ")") {
                const auto parameter = identifier();
                expect(":");
                const auto parameterType = type();
                const auto operand = "%arg." + parameter;
                if (!locals.emplace(parameter, Value{parameterType, operand}).second)
                    throw std::runtime_error("duplicate constructor parameter");
                signature.parameters.push_back(parameterType);
                signature.names.push_back(parameter);
                if (!arguments.empty()) arguments += ", ";
                arguments += irType(parameterType) + " " + operand;
                if (token != ",") break;
                advance();
                if (token == ")") throw std::runtime_error("expected constructor parameter");
            }
        } else {
            arguments = irType(name) + " %self";
            bindMemberFields(name, cls, inheritedFields, true);
        }
        expect(")"); expect("{");
        memberOwner = name;
        beginTrace(name + (constructor ? ".Constructor" : ".Destructor"), site);
        // Constructor initialization publishes one complete aggregate.
        // Destructors use the ordinary Void statement and return verifier.
        if (constructor) {
            expect("Return");
            std::string result;
            if (token == "This") {
                if (cls.constructors.empty())
                    throw robix::DiagnosticFailure(error("Lifecycle001", "Invalid constructor delegation",
                                                        "This requires an earlier constructor overload"));
                advance();
                result = constructorCall(name, cls);
            } else {
                std::string base;
                if (token == "Base") {
                    if (cls.base.empty())
                        throw robix::DiagnosticFailure(error("Lifecycle001", "Invalid base initialization", "the class has no base"));
                    advance();
                    const auto& parent = classes.at(cls.base);
                    if (parent.constructors.empty()) expect("(");
                    base = constructorCall(cls.base, parent);
                    if (parent.constructors.empty()) expect(")");
                    expect(",");
                }
                if (base.empty() && !cls.base.empty() && classes.at(cls.base).destructor &&
                    !classes.at(cls.base).constructors.empty())
                    throw robix::DiagnosticFailure(error("Lifecycle001", "Missing base initialization",
                                                        "initialize the destructible base with Base(...)"));
                expect("Fields"); expect("(");
                result = aggregate(name, cls, base);
                expect(")");
            }
            expect(";");
            if (std::any_of(cls.constructors.begin(), cls.constructors.end(),
                            [&](const Signature& prior) { return prior.parameters == signature.parameters; }))
                throw robix::DiagnosticFailure(error("Lifecycle001", "Duplicate constructor signature", name));
            cls.constructors.push_back(std::move(signature));
            for (const auto& field : allocations) unregisterCleanup(field);
            endTrace();
            instructions += "  ret " + irType(name) + " " + result + "\n";
        } else {
            if (!statements("Void") && !terminateWithError()) returnStatement("Void");
        }
        expect("}");
        traceFrame.clear();
        allocations.clear();
        const auto destructorName = !cls.base.empty() && classes.at(cls.base).destructor ? ".$destructor.body(" : ".$destructor(";
        const auto body = "define internal " + (constructor ? irType(name) : "void") + " @" +
                          name + (constructor ? ".$constructor." + std::to_string(overloadIndex) + "(" : destructorName) + arguments +
                          ") {\n" + entryStorage + instructions.lower() + "}\n";
        memberOwner.clear();
        instructions.clear();
        entryStorage.clear();
        locals.clear();
        mutableSlots.clear();
        return body;
    }

    void classDeclaration(const std::string& instance = {}) {
        const auto start = tokenStart;
        const bool packed = token == "Packed";
        if (packed) advance();
        const bool abstract = token == "Abstract";
        const bool sealed = token == "Sealed";
        if (abstract || sealed) advance();
        const bool structure = token == "Struct";
        if (packed && !structure) throw std::runtime_error("Packed requires Struct");
        if ((abstract || sealed) && token != "Class")
            throw std::runtime_error("Abstract and Sealed require Class");
        advance();
        const auto declared = identifier();
        const auto name = instance.empty() ? declarationName(declared) : instance;
        if (instance.empty() && token == "<") {
            if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");
            rememberTemplate(name, start, tokenStart, false);
            return;
        }
        if (unavailable(name)) throw std::runtime_error("unavailable type name '" + name + "'");

        Class cls;
        const auto outerClass = std::exchange(buildingClass, &cls);
        cls.abstract = abstract;
        cls.sealed = sealed;
        cls.structure = structure;
        cls.packed = packed;
        if (token == ":") {
            advance();
            std::set<std::string> directContracts;
            auto readParent = [&] {
                auto parent = resolveTypeAlias(referenceName(identifier()));
                return typeTemplates.count(parent) ? specialize(parent) : parent;
            };
            auto parent = readParent();
            if (classes.count(parent)) {
                const auto& base = classes.at(parent);
                if (structure || base.structure || base.sealed ||
                    std::any_of(base.fields.begin(), base.fields.end(), [](const Field& field) { return !field.ownership.empty(); }))
                    throw std::runtime_error("cannot inherit from '" + parent + "'");
                cls.base = parent;
                cls.fields = base.fields;
                cls.methods = base.methods;
                cls.contracts = base.contracts;
                parent.clear();
                if (token == ",") { advance(); parent = readParent(); }
            }
            while (!parent.empty()) {
                if (!interfaces.count(parent))
                    throw std::runtime_error("unknown interface '" + parent + "'");
                if (!directContracts.insert(parent).second)
                    throw std::runtime_error("duplicate interface '" + parent + "'");
                cls.contracts.insert(parent);
                if (interfaceParents.count(parent))
                    cls.contracts.insert(interfaceParents.at(parent).begin(), interfaceParents.at(parent).end());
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
            if (token == "Padding") {
                if (!structure || fieldsFinished)
                    throw std::runtime_error("Padding must precede struct methods");
                advance();
                const auto bytes = positiveBudget();
                if (bytes > INT32_MAX) throw std::runtime_error("Padding exceeds supported size");
                expect(";");
                cls.fields.push_back({"", "[" + std::to_string(bytes) + " x i8]", true, {}, true});
                continue;
            }
            if (token == "Offset") {
                if (!packed || fieldsFinished)
                    throw robix::DiagnosticFailure(error("Struct001", "Invalid explicit field offset", "Offset requires a Packed Struct field"));
                advance();
                const auto count = parsedLiteral("UInt32", token, false, tokenStart, position);
                advance();
                expect(";");
                const auto offset = std::stoull(count.operand);
                uint64_t current = 0;
                for (const auto& item : cls.fields) current += packedFieldSize(item.type);
                if (offset < current || offset > INT32_MAX || (token != "Var" && token != "Mut" &&
                    token != "Private" && token != "Public"))
                    throw robix::DiagnosticFailure(error("Struct001", "Invalid explicit field offset", "Offset must precede a field and cannot overlap earlier storage"));
                if (offset != current)
                    cls.fields.push_back({"", "[" + std::to_string(offset - current) + " x i8]", true, {}, true});
                continue;
            }
            const auto modifiers = readModifiers();
            const auto access = modifiers.access;
            if ((access == Access::Protected && structure) || (access == Access::Internal && activePackage.empty()))
                throw robix::DiagnosticFailure(error("Modifier002", "Invalid visibility for this declaration",
                    "Protected requires a class and Internal requires a managed package"));
            const bool hidden = access == Access::Private;
            const bool shared = modifiers.words.count("Static");
            const bool writable = modifiers.words.count("Mut");
            const bool sealedMethod = modifiers.words.count("Sealed");
            const bool overrideMethod = modifiers.words.count("Override");
            const bool abstractMethod = modifiers.words.count("Abstract");
            const bool virtualMethod = modifiers.words.count("Virtual") || abstractMethod || overrideMethod;
            if (sealedMethod && !overrideMethod)
                throw robix::DiagnosticFailure(error("Modifier002", "Invalid sealed member", "Sealed requires Override"));
            if ((virtualMethod && (shared || hidden || writable || structure || (abstractMethod && !abstract))) ||
                (virtualMethod && token != "Function" && !contextual("Property")))
                throw robix::DiagnosticFailure(error("Modifier002", "Invalid dispatch modifier", "dispatch modifiers require a compatible instance member"));
            if (writable) {
                if ((token != "Var" && !contextual("Property")) || shared)
                    throw robix::DiagnosticFailure(error("Modifier002", "Invalid field modifier", "Mut requires an instance Var field or automatic property"));
            }
            if (token == "Const" || (shared && token == "Var")) {
                advance();
                const auto member = identifier();
                if (cls.constants.count(member) || cls.methods.count(member) ||
                    std::any_of(cls.fields.begin(), cls.fields.end(), [&](const Field& item) { return item.name == member; }))
                    throw robix::DiagnosticFailure(error("Class001", "Duplicate class member", member));
                std::string annotation;
                if (token == ":") { advance(); annotation = type(); }
                expect("=");
                constantContext = true;
                const auto initial = annotation.empty() ? value() : typedValue(annotation);
                constantContext = false;
                if (!constantScalar(initial.type) || !literalOperand(initial) || !instructions.empty())
                    throw robix::DiagnosticFailure(error("Class001", "Invalid static initializer", "expected a compile-time scalar"));
                expect(";");
                cls.constants.emplace(member, MemberConstant{initial, access});
                continue;
            }
            if (token == "Var") {
                if (fieldsFinished || shared) throw std::runtime_error("instance fields must precede methods");
                advance();
                const auto field = identifier();
                if (cls.constants.count(field))
                    throw robix::DiagnosticFailure(error("Class001", "Duplicate class member", field));
                for (const auto& existing : cls.fields)
                    if (existing.name == field)
                        throw std::runtime_error("duplicate field '" + field + "'");
                expect(":");
                std::string ownership;
                if (token == "Owned" || token == "Manual") {
                    if (structure || abstract || !hidden || writable)
                        throw std::runtime_error("resource fields require a private concrete class field");
                    ownership = token;
                    advance();
                    expect("Int32");
                }
                const auto fieldType = ownership.empty() ? type() : "Ptr";
                expect(";");
                cls.fields.push_back({field, fieldType, hidden, ownership, false, writable, access, name});
                continue;
            }
            fieldsFinished = true;
            const bool property = contextual("Property");
            const auto methodSite = runtimeDiagnostics ? sourceSpan() : robix::SourceSpan{};
            if (property) contextualKeyword("Property");
            else expect("Function");
            const auto method = identifier();
            if (cls.constants.count(method)) throw robix::DiagnosticFailure(error("Class001", "Duplicate class member", method));
            Signature signature;
            std::string formalOperands;
            if (!property) {
                expect("(");
                while (token != ")") {
                    const auto param = identifier();
                    if (std::find(signature.names.begin(), signature.names.end(), param) != signature.names.end() ||
                        (!shared && std::any_of(cls.fields.begin(), cls.fields.end(), [&](const Field& field) {
                            return field.name == param;
                        })))
                        throw robix::DiagnosticFailure(error("Call001", "Duplicate method parameter", param));
                    expect(":");
                    auto paramType = type();
                    if (!formalOperands.empty()) formalOperands += ", ";
                    formalOperands += irType(paramType) + " %arg." + param;
                    signature.names.push_back(param);
                    signature.parameters.push_back(std::move(paramType));
                    if (token == ")") break;
                    expect(",");
                    if (token == ")") throw robix::DiagnosticFailure(error("Call001", "Missing method parameter", method));
                }
                expect(")");
            }
            if (!property && token == "->") advance();
            else expect(":");
            const auto result = type();
            signature.result = result;
            auto inherited = cls.methods.find(method);
            if (overrideMethod) {
                if (inherited == cls.methods.end() || inherited->second.owner == name ||
                    !inherited->second.virtualMethod || inherited->second.sealedMethod || inherited->second.result != result ||
                    inherited->second.property != property || inherited->second.signature.parameters != signature.parameters)
                    throw std::runtime_error("no matching virtual member to override: " + method);
                if (access != inherited->second.access && access != Access::Public)
                    throw robix::DiagnosticFailure(error("Modifier002", "Override reduces visibility", method));
            } else if (inherited != cls.methods.end()) {
                throw std::runtime_error("duplicate member or missing Override: " + method);
            }
            for (const auto& field : cls.fields)
                if (field.name == method) throw std::runtime_error("member conflicts with field '" + method + "'");
            if (property && token == ";" && !abstractMethod && !overrideMethod && !virtualMethod && !shared) {
                advance();
                cls.fields.push_back({method, result, hidden, {}, false, writable, access, name});
                continue;
            }
            if (writable)
                throw robix::DiagnosticFailure(error("Property001", "Invalid mutable property", "declare an automatic property or write an explicit Set accessor"));
            cls.methods[method] = {result, name, property, shared, hidden, abstractMethod, virtualMethod, signature, sealedMethod};
            cls.methods.at(method).access = access;
            if (abstractMethod) { expect(";"); continue; }
            expect("{");
            const bool accessorForm = property && (token == "Get" || token == "Set" || token == "Public" || token == "Private");
            if (accessorForm) {
                const bool restricted = token == "Private";
                if (restricted || token == "Public") {
                    if (restricted && virtualMethod || hidden && token == "Public")
                        throw robix::DiagnosticFailure(error("Property001", "Invalid getter visibility", method));
                    advance();
                }
                if (token != "Get")
                    throw robix::DiagnosticFailure(error("Property001", "Missing getter", "a computed property requires Get before Set"));
                cls.methods.at(method).access = restricted ? Access::Private : access;
                contextualKeyword("Get"); expect("{");
            }
            memberOwner = name;
            beginTrace(name + "." + method, methodSite);
            if (!shared) {
                bindMemberFields(name, cls, inheritedFieldCount, false);
                locals.emplace("This", Value{name, "%self"});
            }
            for (size_t index = 0; index < signature.names.size(); ++index) {
                const auto& param = signature.names[index];
                locals.emplace(param, Value{signature.parameters[index], "%arg." + param});
            }
            if (!statements(result) && !terminateWithError()) returnStatement(result);
            expect("}");
            if (accessorForm) {
                if (token != "}") {
                    const bool restricted = token == "Private";
                    if (restricted || token == "Public") {
                        if (hidden && token == "Public")
                            throw robix::DiagnosticFailure(error("Property001", "Invalid setter visibility", method));
                        advance();
                    }
                    if (token != "Set" || shared || virtualMethod)
                        throw robix::DiagnosticFailure(error("Property001", "Invalid setter", "Set requires a nonvirtual instance property"));
                    contextualKeyword("Set"); expect("(");
                    const auto storage = identifier();
                    const auto first = cls.fields.begin() + static_cast<std::ptrdiff_t>(inheritedFieldCount);
                    const auto field = std::find_if(first, cls.fields.end(), [&](const Field& item) { return item.name == storage; });
                    if (field == cls.fields.end() || !field->writable || field->type != result)
                        throw robix::DiagnosticFailure(error("Property001", "Invalid setter storage", "Set requires a mutable field of the property type in this class"));
                    expect(")"); expect(";");
                    cls.methods.at(method).setterField = storage;
                    cls.methods.at(method).setterAccess = restricted ? Access::Private : access;
                }
                expect("}");
            }
            traceFrame.clear();
            allocations.clear();
            bodies += "define " + packageLinkage() + irType(result) + " @" + name + "." + method + "(" +
                      (shared ? "" : irType(name) + " %self" + (formalOperands.empty() ? "" : ", ")) +
                      formalOperands + ") {\n" + entryStorage + instructions.lower() + "}\n";
            memberOwner.clear();
            instructions.clear();
            entryStorage.clear();
            locals.clear();
            mutableSlots.clear();
        }
        expect("}");
        buildingClass = outerClass;
        if (std::any_of(cls.fields.begin(), cls.fields.end(), [](const Field& field) {
                return !field.ownership.empty();
            }) && (cls.constructors.empty() || !cls.destructor))
            throw std::runtime_error("resource fields require Constructor and Destructor");
        const bool ownDestructor = cls.destructor;
        const bool baseDestructor = !cls.base.empty() && classes.at(cls.base).destructor;
        if (baseDestructor) {
            if (abstract || (cls.constructors.empty() && !classes.at(cls.base).constructors.empty()))
                throw robix::DiagnosticFailure(error("Lifecycle001", "Invalid destructible inheritance",
                                                    "a destructible base requires a concrete derived class and matching initialization"));
            cls.destructor = true;
        }
        for (const auto& [method, declaration] : cls.methods)
            if (declaration.abstract && !abstract)
                throw std::runtime_error(name + " must override abstract member " + method);
        for (const auto& contract : cls.contracts)
            for (const auto& [method, required] : interfaces.at(contract)) {
                const auto implementation = cls.methods.find(method);
                if (implementation == cls.methods.end() || implementation->second.result != required.signature.result ||
                    implementation->second.shared || implementation->second.property != required.property ||
                    implementation->second.access != Access::Public || implementation->second.signature.parameters != required.signature.parameters)
                    throw std::runtime_error(name + " does not implement " + contract + "." + method);
            }
        std::string layout;
        for (const auto& field : cls.fields) {
            if (!layout.empty()) layout += ", ";
            layout += irType(field.type);
        }
        if (!structure) layout += layout.empty() ? "i64" : ", i64";
        definitions += irType(name) + (packed ? " = type <{ " : " = type { ") +
                       layout + (packed ? " }>\n" : " }\n") + bodies;
        if (cls.destructor) {
            const auto layout = irType(name);
            definitions += "define internal void @" + name + ".$unwind(ptr %saved) {\n"
                           "  %object = load " + layout + ", ptr %saved\n"
                           "  call void @" + name + ".$destructor(" + layout + " %object)\n"
                           "  ret void\n}\n";
        }
        const auto& stored = classes.emplace(name, std::move(cls)).first->second;
        if (baseDestructor) {
            const auto parent = stored.base;
            const auto layout = irType(parent);
            declareCleanupRuntime();
            const auto subobject = asBase({name, "%self"}, parent);
            definitions += "define internal void @" + name + ".$destructor(" + irType(name) + " %self) {\n" +
                           instructions.lower() + "  %context = alloca " + layout + "\n" +
                           "  %cleanup = alloca %robix.cleanup\n" +
                           "  store " + layout + " " + subobject + ", ptr %context\n" +
                           "  call void @robix.cleanup.push(ptr %cleanup, ptr %context, ptr @" + parent + ".$unwind)\n";
            if (ownDestructor)
                definitions += "  call void @" + name + ".$destructor.body(" + irType(name) + " %self)\n";
            definitions += "  call void @robix.cleanup.remove(ptr %cleanup)\n  call void @" + parent +
                           ".$destructor(" + layout + " " + subobject + ")\n  ret void\n}\n";
            instructions.clear();
        }
        if (stored.abstract) return;
        std::set<std::string> emitted;
        for (const auto& contract : stored.contracts)
            for (const auto& [method, required] : interfaces.at(contract)) {
                if (!emitted.insert(method).second) continue;
                const auto& result = required.signature.result;
                const auto& implementation = stored.methods.at(method);
                Value receiver{name, emit("load " + irType(name) + ", ptr %context")};
                const auto operand = asBase(receiver, implementation.owner);
                std::vector<Value> forwarded;
                for (size_t index = 0; index < required.signature.parameters.size(); ++index)
                    forwarded.push_back({required.signature.parameters[index], "%arg" + std::to_string(index)});
                const auto formals = methodOperands(forwarded, "ptr %context");
                const auto actuals = methodOperands(forwarded, irType(implementation.owner) + " " + operand);
                const auto value = emit("call " + irType(result) + " @" + implementation.owner +
                                        "." + method + "(" + actuals + ")");
                definitions += "define internal " + irType(result) + " " + thunkName(name, method) +
                               "(" + formals + ") {\n" + entryStorage + instructions.lower() + "  ret " + irType(result) +
                               " " + value + "\n}\n";
                instructions.clear();
            }
    }

    std::set<std::string> genericFunctions;
    std::map<std::string, std::set<std::string>> functionConstraints;
    std::map<std::string, std::string> functionTypeDefaults;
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
        if (name == "Main" && (!functions.count(name) || !exitCodeType(functions.at(name).result))) return "main";
        if (name.find('.') != std::string::npos) return name;
        return "Robix." + name;
    }

    bool unavailable(const std::string& name) const {
        return interruptHandlers.count(name) || dmaContracts.count(name) || allocators.count(name) || statementSyntax.count(name) || expressionSyntax.count(name) ||
               declarationSyntax.count(name) || exitCodeType(name) || exitCatalogs.count(name) || rx_kernel_primitive(name.c_str()) || rx_reserved_word(name.c_str()) || typeTemplates.count(name) || enums.count(name) || interfaces.count(name) || classes.count(name) || functions.count(name) ||
               constants.count(name) || typeAliases.count(name) || packagePrefixes.count(name) || packageAttributes.count(name);
    }

    void functionDeclaration(bool package, bool infix = false, bool foreign = false, bool overload = false,
                             bool unsafeForeign = false, bool compileTime = false, bool forward = false) {
        auto attributes = std::move(appliedAttributes);
        appliedAttributes.clear();
        if (foreign && (package || !packageScope.empty())) throw std::runtime_error("managed packages cannot declare native Extern callbacks");
        const auto declarationSite = runtimeDiagnostics || infix || warnRawExit ? sourceSpan() : robix::SourceSpan{};
        std::string convention;
        if (foreign && (token == "Cdecl" || token == "Win64" || token == "SysV64")) {
            if (token != "Cdecl") {
#if defined(_M_X64) || defined(__x86_64__)
                convention = token == "Win64" ? "win64cc " : "x86_64_sysvcc ";
#else
                throw std::runtime_error("calling convention requires an x86-64 target");
#endif
            }
            advance();
        }
        expect("Function");
        const auto leaf = identifier();
        if (compileTime && leaf == "Main")
            throw robix::DiagnosticFailure(error("Binding004", "Invalid constant function", "Main must be an ordinary function"));
        if (package && leaf == "Main") throw std::runtime_error("packages cannot declare the application entry point");
        const bool subjectMain = readingTestSubject && leaf == "Main";
        const auto declaredName = subjectMain ? std::string("SubjectMain") :
            infix ? extensionName(leaf) : declarationName(leaf);
        auto name = declaredName;
        if (overload) {
            if (declaredName == "Main" || !functions.count(declaredName) || external.count(declaredName) ||
                genericFunctions.count(declaredName) || constantGenerics.count(declaredName) ||
                infixFunctions.count(declaredName) || functions.at(declaredName).result == "Void" ||
                functions.at(declaredName).variadic ||
                std::find(functions.at(declaredName).parameters.begin(), functions.at(declaredName).parameters.end(),
                          "$OwnedCell") != functions.at(declaredName).parameters.end() ||
                !functions.at(declaredName).thrown.empty())
                throw std::runtime_error("Overload requires an existing concrete value-returning function");
            auto& group = overloads[declaredName];
            if (group.empty()) group.push_back(declaredName);
            name += "$" + std::to_string(group.size());
            if (token == "<") throw std::runtime_error("generic overload declarations are unsupported");
        }
        activeFunction = name;
        const bool completesForward = !forward && forwardFunctions.count(name);
        if (foreign && name.rfind("mem_", 0) == 0)
            throw std::runtime_error("reserved internal memory-service symbol");
        if ((unavailable(name) && !completesForward) || (package && name == "Main"))
            throw std::runtime_error("unavailable function name '" + name + "'");
        std::string constantParameter;
        if ((forward || completesForward) && (compileTime || foreign || overload || infix || leaf == "Main" || token == "<"))
            throw robix::DiagnosticFailure(error("Call001", "Invalid forward signature", "use a concrete named function without modifiers"));
        if (compileTime && token == "<")
            throw robix::DiagnosticFailure(error("Binding004", "Invalid constant function", "use concrete scalar types"));
        if (token == "<") {
            advance();
            if (token == "Const") {
            if (foreign || infix || leaf == "Main") throw std::runtime_error("invalid constant generic declaration");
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
                    readGenericConstraints(functionConstraints[name]);
                }
                if (token == "=") { advance(); functionTypeDefaults.emplace(name, type()); }
                expect(">");
                genericFunctions.insert(name);
            }
        }
        expect("(");
        Signature sig;
        std::vector<std::string> constantParameters;
        std::string args;
        bool optional = false;
        while (token != ")") {
            const bool pack = token == "...";
            if (pack) advance();
            const bool writable = token == "Mut";
            if (writable) advance();
            const auto param = identifier();
            expect(":");
            std::string declared;
            if (token == "Owned") {
                if (writable || pack || foreign || forward || completesForward || infix || compileTime ||
                    overload || !parameterType.empty() || !constantParameter.empty())
                    throw robix::DiagnosticFailure(error("Call001", "Invalid ownership parameter", "Owned<Int32> requires an ordinary concrete function"));
                advance();
                expect("<");
                if (type() != "Int32")
                    throw robix::DiagnosticFailure(error("Call001", "Invalid ownership parameter", "expected Owned<Int32>"));
                expect(">");
                declared = "$OwnedCell";
            } else {
                declared = type(false, !foreign, false, !foreign);
            }
            if (pack) {
                if (writable || foreign || forward || completesForward || compileTime || infix || overload ||
                    !parameterType.empty() || !constantParameter.empty() || optional || token != ")" ||
                    declared != "Int32" || leaf == "Main" ||
                    std::find(sig.parameters.begin(), sig.parameters.end(), "$OwnedCell") != sig.parameters.end())
                    throw robix::DiagnosticFailure(error("Call001", "Invalid variadic parameter",
                                                        "declare ...name: Int32 last in an ordinary concrete function"));
                sig.variadic = true;
                declared = "$ArgumentPack";
            }
            const bool reference = declared.rfind("$Ref:", 0) == 0 || declared.rfind("$MutRef:", 0) == 0;
            if (writable && (foreign || compileTime || forward || reference || !constantScalar(declared)))
                throw robix::DiagnosticFailure(error("Call001", "Invalid mutable parameter", "Mut requires an ordinary scalar parameter"));
            Value fallback;
            if (token == "=") {
                if (foreign || infix || overload || forward || completesForward || reference || !constantScalar(declared))
                    throw robix::DiagnosticFailure(error("Call001", "Invalid default parameter", "default arguments require concrete scalar value parameters"));
                advance();
                constantContext = true;
                const auto instructionCount = instructions.size();
                fallback = typedValue(declared);
                constantContext = false;
                if (!literalOperand(fallback) || instructions.size() != instructionCount)
                    throw robix::DiagnosticFailure(error("Call001", "Invalid default argument", "expected a compile-time scalar"));
                optional = true;
            } else if (optional) {
                throw robix::DiagnosticFailure(error("Call001", "Required parameter after a default", "declare required parameters first"));
            }
            const auto operand = "%arg." + param;
            if (locals.count(param) || allocation(param))
                throw std::runtime_error("duplicate parameter '" + param + "'");
            if (declared == "$OwnedCell") trackAllocation({param, operand, false, {}});
            else locals.emplace(param, Value{declared, operand, reference ? "$argument:" + param : ""});
            if (writable) {
                const auto slot = reserveEntry(irType(declared));
                storeValue({declared, operand}, slot);
                mutableSlots.emplace(param, slot);
            }
            sig.parameters.push_back(declared);
            sig.names.push_back(param);
            sig.defaults.push_back(std::move(fallback));
            if (compileTime) constantParameters.push_back(param);
            args += irType(declared) + " " + operand;
            if (token != ",") break;
            advance();
            if (token == ")") throw std::runtime_error("expected parameter");
            args += ", ";
        }
        expect(")");
        if (token == "->") advance();
        else expect(":");
        sig.result = type(true, false, false, false, true);
        if (token == "Where") {
            if (parameterType.empty())
                throw robix::DiagnosticFailure(error("Generic001", "Where requires a type parameter", name));
            std::vector<std::set<std::string>> constraints{functionConstraints[name]};
            readWhere({parameterType}, constraints);
            functionConstraints[name] = std::move(constraints.front());
        }
        if (functionTypeDefaults.count(name)) {
            const auto& fallback = functionTypeDefaults.at(name);
            if (fallback == "$T")
                throw robix::DiagnosticFailure(error("Generic001", "Recursive generic default", name));
            if (functionConstraints.count(name)) validateGeneric(functionConstraints.at(name), fallback);
        }
        if (sig.result == "Never" && (foreign || infix || overload || !parameterType.empty() ||
                                      !constantParameter.empty() || token == "Throws"))
            throw robix::DiagnosticFailure(error("Type004", "Invalid Never function",
                                                "Never requires a concrete ordinary function without Throws"));
        if (compileTime && (token == "Throws" || !constantScalar(sig.result) ||
            !std::all_of(sig.parameters.begin(), sig.parameters.end(), constantScalar)))
            throw robix::DiagnosticFailure(error("Binding004", "Invalid constant function",
                                                "parameters and results must be scalar, and the function cannot throw"));
        if (token == "Throws") {
            if (freestanding || foreign || infix || overload || leaf == "Main" ||
                !parameterType.empty() || !constantParameter.empty())
                throw std::runtime_error("Throws requires a hosted concrete Robix function");
            advance();
            sig.thrown = type();
            if (!exceptionType(sig.thrown)) throw std::runtime_error("Throws requires a user-defined enum or struct");
            if (!args.empty()) args += ", ";
            if (sig.result != "Void") args += "ptr %exception.result, ";
            args += "ptr %exception.error";
        }
        if (!constantParameter.empty()) args = "i32 %const" + (args.empty() ? "" : ", " + args);
        if (leaf == "Main") {
            if (!args.empty() || !parameterType.empty() ||
                (sig.result != "Int32" && (freestanding || !exitCodeType(sig.result)))) {
                auto issue = error("Exit005", "Invalid application entry point",
                    freestanding ? "Main must take no arguments and return Int32 in freestanding code" :
                                   "Main must take no arguments and return ExitCode or Int32");
                issue.expected = freestanding ? "Int32" : "ExitCode or Int32";
                issue.actual = sig.result;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            if (warnRawExit && !freestanding && !foreign && sig.result == "Int32") warnIntegerExit(declarationSite);
        }
        if (sig.result == "$T" &&
            std::find(sig.parameters.begin(), sig.parameters.end(), "$T") == sig.parameters.end())
            throw std::runtime_error("generic return requires a borrowed parameter of its type");
        if (forward) {
            expect(";");
            functions.emplace(name, std::move(sig));
            forwardFunctions.insert(name);
            locals.clear();
            activeFunction.clear();
            return;
        }
        if (completesForward) {
            const auto& prior = functions.at(name);
            if (sig.parameters != prior.parameters || sig.names != prior.names || sig.result != prior.result ||
                sig.thrown != prior.thrown)
                throw robix::DiagnosticFailure(error("Call001", "Definition differs from forward signature", name));
            forwardFunctions.erase(name);
        }
        if (infix) {
            checkExtensionName(leaf);
            registerInfix(name, sig);
            syntaxOrigins.emplace(name, declarationSite);
            extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
            if (!activePackage.empty()) verifyExtensionFunction(name, sig);
        }
        if (overload) {
            if (sig.result == "Void") throw std::runtime_error("overloads must return a value");
            auto& group = overloads.at(declaredName);
            for (const auto& candidate : group)
                if (std::any_of(functions.at(candidate).defaults.begin(), functions.at(candidate).defaults.end(),
                                [](const Value& value) { return !value.type.empty(); }))
                    throw robix::DiagnosticFailure(error("Call001", "Default argument in overload set", declaredName));
                else if (functions.at(candidate).parameters == sig.parameters)
                    throw std::runtime_error("duplicate overload signature for '" + declaredName + "'");
            group.push_back(name);
        }
        functions.emplace(name, sig);
        for (const auto& attribute : attributes) {
            const auto& rule = packageAttributes.at(attribute);
            if (foreign) throw std::runtime_error("package attributes require a Robix function body");
            if (rule.check == "ReturnsBool" && sig.result != "Bool") {
                auto issue = error("Package009", "Package validator rejected function", attribute + " requires a Bool result");
                issue.expected = "Bool";
                issue.actual = sig.result;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            if (rule.check == "NoAllocation") noAllocationContracts.insert(symbol(name));
            if (rule.check == "StackLimit") {
                const auto existing = localMemoryBudgets.find(symbol(name));
                localMemoryBudgets[symbol(name)] = existing == localMemoryBudgets.end() ? rule.limit :
                                                  std::min(existing->second, rule.limit);
            }
        }
        if (foreign) {
            if (leaf == "Main" || !parameterType.empty()) throw std::runtime_error("invalid extern declaration");
            expect(";");
            activeFunction.clear();
            external.insert(name);
            if (unsafeForeign) unsafeExternals.insert(name);
            if (!convention.empty()) callingConventions.emplace(name, convention);
            definitions += "declare " + convention + irType(sig.result) + " @" + symbol(name) + "(" + args + ")\n";
            locals.clear();
            return;
        }
        const bool expression = token == "=>";
        if (expression && (compileTime || sig.result == "Void" || sig.result == "Never"))
            throw robix::DiagnosticFailure(error("Call001", "Invalid expression-bodied function", "use a block body for this function"));
        expect(expression ? "=>" : "{");
        functionThrows = sig.thrown;
        beginTrace(declaredName, declarationSite);
        if (expression) {
            const auto result = typedValue(sig.result);
            expect(";");
            emitReturn(result);
        } else if (compileTime) {
            const auto body = sourceSpan();
            if (token != "Return")
                throw robix::DiagnosticFailure(error("Binding004", "Invalid constant function", "use a single Return expression"));
            const auto first = position;
            size_t last;
            constantBody = true;
            returnStatement(sig.result, &last);
            constantBody = false;
            constantFunctions.emplace(name, ConstantFunction{std::move(constantParameters),
                source.substr(first, last - first), sourcePath, packageScope, activePackage, legacyPackage,
                body.line - 1, body.endColumn - 1});
        } else {
            if (!statements(sig.result) && !terminateWithError()) returnStatement(sig.result);
        }
        if (!expression) expect("}");
        traceFrame.clear();
        functionThrows.clear();
        allocations.clear();
        definitions += "define " + packageLinkage() +
                       (sig.thrown.empty() ? irType(sig.result) : "i1") + " @" + symbol(name) + "(" + args + ") {\n" +
                       entryStorage + instructions.lower() + "}\n";
        locals.clear();
        mutableSlots.clear();
        instructions.clear();
        entryStorage.clear();
        parameterType.clear();
        activeFunction.clear();
    }

    bool immutableAssignment() {
        if (token.empty() || !rx_ident_start(token.front()) || mutableSlots.count(token)) return false;
        const auto next = nextLexeme();
        if (next.kind != robix::TokenKind::Operator || !assignmentOperator(source.substr(next.start, next.end - next.start)))
            return false;
        if (locals.count(token) || constants.count(token)) return true;
        if (activePackage.empty() && importScope().selected.empty() && importScope().wildcards.empty()) return false;
        const auto spelling = token;
        const auto first = tokenStart, last = position;
        advance();
        const bool constant = constants.count(referenceName(spelling));
        token = spelling;
        tokenStart = first;
        position = last;
        return constant;
    }

    static const std::map<std::string, std::string>& compoundAssignments() {
        static const std::map<std::string, std::string> operators{
            {"+=", "add"}, {"-=", "sub"}, {"*=", "mul"}, {"&=", "and"}, {"|=", "or"}, {"^=", "xor"}
        };
        return operators;
    }

    static bool assignmentOperator(const std::string& word) {
        return word == "=" || word == "?" "?=" || compoundAssignments().count(word);
    }

    void assignIfAbsent(const std::string& type, const std::string& slot) {
        if (!nullableType(type))
            throw robix::DiagnosticFailure(error("Null001", "Invalid coalescing assignment", "target must be nullable"));
        const auto prior = loadValue(type, slot);
        const auto present = optionalPresent(prior);
        const auto label = std::to_string(nextRegister++);
        const auto assign = "optionalAssign" + label, done = "optionalAssigned" + label;
        instructions += "  br i1 " + present + ", label %" + done + ", label %" + assign + "\n" + assign + ":\n";
        const ConditionalExpression branch(conditionalExpressionDepth);
        const auto value = typedValue(type.substr(0, type.size() - 1));
        expect(";");
        storeValue(optionalSome(value), slot);
        instructions += "  br label %" + done + "\n" + done + ":\n";
    }

    Value applyCompound(const std::string& op, const Value& prior, Value data) {
        const auto& opcode = compoundAssignments().at(op);
        const auto& type = data.type;
        const bool bitwise = op == "&=" || op == "|=" || op == "^=";
        if (integerWidth(type) && !bitwise) return arithmetic(opcode, prior, data, "Checked");
        if (bitwise && (integerWidth(type) || type == "Bool"))
            data.operand = emit(opcode + " " + irType(type) + " " + prior.operand + ", " + data.operand);
        else if (!bitwise && floatType(type))
            data.operand = emit("f" + opcode + " " + irType(type) + " " + prior.operand + ", " + data.operand);
        else throw robix::DiagnosticFailure(error("Expression001", "Invalid compound assignment", op + " cannot be used with " + type));
        return data;
    }

    bool startsStatement() {
        return token == "{" || token == ";" || token == "Var" || token == "Mut" || token == "Let" || token == "Async" || token == "Await" ||
               token == "Asm" || token == "Release" || token == "DropShared" || token == "WriteCell" ||
               token == "WriteRef" || token == "BufferWrite" || token == "ScopeBudget" ||
               mutableSlots.count(token) || allocation(token) || token == "Unsafe" || token == "If" ||
               token == "While" || token == "Try" || token == "Report" || statementSyntax.count(syntaxKey(token)) ||
               immutableAssignment() || voidCallAtCursor();
    }

    void requireTerminatedBoundary() {
        if (!token.empty() && token != "}")
            throw robix::DiagnosticFailure(error("Flow001", "Unreachable statement", "the preceding statement leaves this scope unconditionally"));
    }

    bool scopedBlock(const std::string& resultType) {
        if (blockDepth >= 128)
            throw robix::DiagnosticFailure(error("Flow001", "Block nesting limit", "lexical blocks exceed 128 nested levels"));
        struct BlockDepth {
            size_t& depth;
            explicit BlockDepth(size_t& value) : depth(value) { ++depth; }
            ~BlockDepth() { --depth; }
        } nesting(blockDepth);
        expect("{");
        auto savedLocals = locals;
        auto savedSlots = mutableSlots;
        const auto outerScope = allocationScope;
        allocationScope = allocations.size();
        auto terminated = statements(resultType) || terminateWithError();
        if (!terminated && token == "Return") {
            returnStatement(resultType);
            terminated = true;
        }
        expect("}");
        if (!terminated) {
            cleanup(allocationScope);
            mergeLetTypes(savedLocals, false);
        }
        allocations.resize(allocationScope);
        allocationScope = outerScope;
        locals = std::move(savedLocals);
        mutableSlots = std::move(savedSlots);
        return terminated;
    }

    bool statements(const std::string& resultType) {
        while (startsStatement()) {
            bool terminated = false;
            if (token == ";") advance();
            else if (token == "{") terminated = scopedBlock(resultType);
            else if (token == "ScopeBudget") {
                advance();
                expect("(");
                const auto budget = positiveBudget();
                expect(")");
                entryStorage += "  ; robix.scope.budget " + std::to_string(budget) + "\n";
                terminated = scopedBlock(resultType);
                entryStorage += "  ; robix.scope.end\n";
            } else terminated = statement(resultType);
            if (terminated) {
                requireTerminatedBoundary();
                return true;
            }
        }
        return false;
    }

    bool exceptionType(const std::string& name) const {
        const auto found = classes.find(name);
        return enums.count(name) || (found != classes.end() && found->second.structure);
    }

    void returnStatement(const std::string& resultType, size_t* expressionEnd = nullptr) {
        if (resultType == "Never")
            throw robix::DiagnosticFailure(error("Type004", "Never function has a returning path",
                                                "every path must terminate without returning a value"));
        if (scriptEntry && warnRawExit && !freestanding && !scriptExitWarned) {
            warnIntegerExit(sourceSpan());
            scriptExitWarned = true;
        }
        if (token != "Return" && token == "}" && resultType != "Void")
            throw robix::DiagnosticFailure(error("Call002", "Missing return value", "every returning path must produce " + resultType));
        expect("Return");
        Value returned{resultType, {}};
        if (resultType != "Void") returned = typedValue(resultType);
        if (expressionEnd) *expressionEnd = tokenStart;
        expect(";");
        requireTerminatedBoundary();
        emitReturn(returned);
    }

    void emitReturn(const Value& returned) {
        const auto& resultType = returned.type;
        cleanup();
        endTrace();
        if (functionThrows.empty()) {
            instructions += "  ret " + irType(resultType) + (resultType == "Void" ? "" : " " + returned.operand) + "\n";
        } else {
            if (resultType != "Void") storeValue(returned, "%exception.result");
            instructions += "  ret i1 false\n";
        }
    }

    uint64_t packedFieldSize(const std::string& type) {
        if (const auto width = integerWidth(type)) return width / 8;
        if (type == "Bool") return 1;
        if (type == "Char" || type == "Float32" || enums.count(type)) return 4;
        if (type == "Float64") return 8;
        if (type == "Ptr" || type == "Ptr?" || textType(type) || exitCodeType(type)) return sizeof(void*);
        if (!type.empty() && type.front() == '[') return std::stoull(type.substr(1));
        if (const auto array = arrayTypes.find(type); array != arrayTypes.end())
            return packedFieldSize(array->second.first) * array->second.second;
        if (const auto aggregate = classes.find(type); aggregate != classes.end() && aggregate->second.packed) {
            uint64_t total = 0;
            for (const auto& field : aggregate->second.fields) total += packedFieldSize(field.type);
            return total;
        }
        throw robix::DiagnosticFailure(error("Struct001", "Cannot establish explicit field offset", "unsupported packed predecessor " + type));
    }

    void unwindResources(size_t depth) {
        for (size_t index = allocations.size(); index > depth; --index) {
            const auto& item = allocations[index - 1];
            if (!item.address.empty() && item.kind != "field" && item.kind != "buffer") releaseAllocation(item);
        }
    }

    bool dispatchException(const Value& errorValue) {
        const auto handler = std::find_if(catchTargets.rbegin(), catchTargets.rend(),
            [&](const CatchTarget& target) { return target.type == errorValue.type; });
        if (handler != catchTargets.rend()) {
            storeValue(errorValue, handler->slot);
            unwindResources(handler->allocationCount);
            instructions += "  br label %" + handler->label + "\n";
            return true;
        }
        if (functionThrows != errorValue.type) return false;
        storeValue(errorValue, "%exception.error");
        unwindResources(0);
        endTrace();
        instructions += "  ret i1 true\n";
        return true;
    }

    Value checkedCall(const std::string& name, const Signature& signature, std::string args,
                      const robix::SourceSpan& site) {
        const auto suffix = std::to_string(nextRegister++);
        const auto failed = "callCatch" + suffix;
        const auto success = "callPass" + suffix;
        const auto errorSlot = reserveEntry(irType(signature.thrown));
        std::string resultSlot;
        if (!args.empty()) args += ", ";
        if (signature.result != "Void") {
            resultSlot = reserveEntry(irType(signature.result));
            args += "ptr " + resultSlot + ", ";
        }
        const auto status = emit("call i1 @" + symbol(name) + "(" + args + "ptr " + errorSlot + ")");
        instructions += "  br i1 " + status + ", label %" + failed + ", label %" + success + "\n" + failed + ":\n";
        if (!dispatchException(loadValue(signature.thrown, errorSlot))) {
            auto issue = error("Exception003", "Unhandled throwing call", name + " can throw " + signature.thrown);
            issue.span = site;
            issue.suggestion = "Catch " + signature.thrown + " here or add it to the enclosing Throws declaration.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        instructions += success + ":\n";
        return signature.result == "Void" ? Value{"Void", {}} : loadValue(signature.result, resultSlot);
    }

    bool terminateWithError() {
        if (token == "Break" || token == "Continue") {
            if (loopTargets.empty())
                throw robix::DiagnosticFailure(error("Flow002", "Loop transfer outside a loop", token + " requires an enclosing loop"));
            const bool breaks = token == "Break";
            auto& loop = loopTargets.back();
            advance();
            expect(";");
            requireTerminatedBoundary();
            cleanup(loop.allocationDepth);
            if (breaks) loop.breaks = true;
            else loop.continues = true;
            instructions += "  br label %" + (breaks ? loop.end : loop.next) + "\n";
            return true;
        }
        if (callAtCursor("Never")) {
            primary(true);
            expect(";");
            requireTerminatedBoundary();
            return true;
        }
        if (token != "Throw" && token != "Panic" && token != "Terminate") return false;
        const bool panic = token == "Panic";
        const bool terminate = token == "Terminate";
        const auto site = sourceSpan();
        advance();
        if (terminate) {
            if (!freestanding) throw std::runtime_error("Terminate requires the freestanding profile");
            expect("(");
            const auto status = typedValue("Int32");
            expect(")"); expect(";");
            requireTerminatedBoundary();
            terminationUsed = true;
            // Abrupt termination leaves every active scope, including caller scopes.
            declareCleanupRuntime();
            instructions.append(robix::ir::Unwind{});
            instructions += "  call void @robix.terminate(i32 " + status.operand + ")\n  unreachable\n";
            return true;
        }
        if (!panic) {
            if (freestanding) throw std::runtime_error("Throw requires hosted exception handling");
            const auto errorValue = value();
            if (!exceptionType(errorValue.type) || errorValue.freshOwner)
                throw robix::DiagnosticFailure(error("Exception001", "Invalid exception payload",
                                                    "Throw requires a user-defined enum or struct"));
            expect(";");
            requireTerminatedBoundary();
            if (dispatchException(errorValue)) return true;
        } else {
            expect(";");
            requireTerminatedBoundary();
        }
        runtimeFailure(panic ? "Panic" : "UnhandledException", site);
        declareCleanupRuntime();
        instructions.append(robix::ir::Unwind{});
        abortExecution(6);
        return true;
    }

    void finishErrorBlock(const std::string& resultType, const std::string& next, size_t depth) {
        if (!statements(resultType) && !terminateWithError()) {
            if (token == "Return") returnStatement(resultType);
            else {
                cleanup(depth);
                instructions += "  br label %" + next + "\n";
            }
        }
        expect("}");
        allocations.resize(depth);
    }

    void tryStatement(const std::string& resultType) {
        advance();
        if (freestanding) throw std::runtime_error("Try requires hosted exception handling");
        expect("{");
        const auto firstToken = token;
        const auto firstStart = tokenStart, firstEnd = position;
        size_t depth = 1;
        while (depth != 0 && !token.empty()) {
            if (token == "{") ++depth;
            else if (token == "}") --depth;
            advance();
        }
        expect("Catch"); expect("(");
        const auto name = identifier();
        expect(":");
        const auto caught = type();
        if (!exceptionType(caught) || locals.count(name) || allocation(name))
            throw robix::DiagnosticFailure(error("Exception002", "Invalid catch binding",
                                                "Catch requires a fresh enum or struct binding"));
        expect(")");
        const auto handlerToken = token;
        const auto handlerStart = tokenStart, handlerEnd = position;
        token = firstToken;
        tokenStart = firstStart;
        position = firstEnd;
        const auto suffix = std::to_string(nextRegister++);
        const auto handler = "caught" + suffix;
        const auto join = "tryEnd" + suffix;
        const auto slot = reserveEntry(irType(caught));
        const auto outerLocals = locals;
        const auto outerSlots = mutableSlots;
        const auto outerScope = allocationScope;
        allocationScope = allocations.size();
        catchTargets.push_back({caught, slot, handler, allocationScope});
        finishErrorBlock(resultType, join, allocationScope);
        catchTargets.pop_back();
        locals = outerLocals;
        forgetLetTypes(locals);
        mutableSlots = outerSlots;
        token = handlerToken;
        tokenStart = handlerStart;
        position = handlerEnd;
        expect("{");
        instructions += handler + ":\n";
        locals.emplace(name, loadValue(caught, slot));
        finishErrorBlock(resultType, join, allocationScope);
        allocationScope = outerScope;
        locals = outerLocals;
        forgetLetTypes(locals);
        mutableSlots = outerSlots;
        instructions += join + ":\n";
    }

    void applyNarrowing(const Value& predicate) {
        if (predicate.narrowedBinding.empty()) return;
        for (auto& [name, local] : locals)
            if ((isLet(local) || nullableType(local.type) && !mutableSlots.count(name)) &&
                local.operand == predicate.narrowedBinding) local.currentType = predicate.narrowedType;
    }

    bool conditionalStatement(const std::string& resultType) {
        if (conditionalDepth >= 128)
            throw robix::DiagnosticFailure(error("Flow002", "Conditional nesting limit", "conditionals exceed 128 nested levels"));
        struct ConditionalDepth {
            size_t& depth;
            explicit ConditionalDepth(size_t& value) : depth(value) { ++depth; }
            ~ConditionalDepth() { --depth; }
        } nesting(conditionalDepth);
        expect("If"); expect("(");
        const auto predicate = typedValue("Bool");
        expect(")");
        const auto id = std::to_string(nextRegister++);
        const auto positive = "ifTrue" + id, negative = "ifFalse" + id, join = "ifEnd" + id;
        instructions += "  br i1 " + predicate.operand + ", label %" + positive + ", label %" + negative +
                        "\n" + positive + ":\n";
        auto before = locals;
        applyNarrowing(predicate);
        const bool trueEnds = scopedBlock(resultType);
        if (!trueEnds) instructions += "  br label %" + join + "\n";
        auto trueLocals = std::exchange(locals, before);
        instructions += negative + ":\n";
        bool falseEnds = false;
        if (token == "Else") {
            advance();
            falseEnds = token == "If" ? conditionalStatement(resultType) : scopedBlock(resultType);
        }
        if (!falseEnds) instructions += "  br label %" + join + "\n";
        if (trueEnds && falseEnds) return true;
        if (falseEnds) locals = std::move(trueLocals);
        else if (!trueEnds) {
            for (auto& [name, local] : locals)
                if ((isLet(local) || nullableType(local.type)) && local.currentType != trueLocals.at(name).currentType)
                    local.currentType.clear();
        }
        instructions += join + ":\n";
        return false;
    }

    bool loopStatement(const std::string& resultType) {
        const auto form = token;
        const bool range = form == "RangeLoop", counted = form == "CountedLoop";
        const bool postTest = form == "PostTestLoop", infinite = form == "InfiniteLoop";
        if (form != "While" && !syntaxDepth)
            throw robix::DiagnosticFailure(error("Flow002", "Package loop syntax requires an import", "import the corresponding Robix.Language syntax"));
        advance();
        forgetLetTypes(locals);
        const auto outside = locals;
        const auto id = std::to_string(nextRegister++);
        const auto test = "loopTest" + id, body = "loopBody" + id, step = "loopStep" + id, end = "loopEnd" + id;
        std::string indexName, remaining;
        Value limit;
        bool inclusive = false;
        if (counted || range) {
            expect("(");
            if (range) {
                indexName = identifier();
                if (locals.count(indexName) || allocation(indexName))
                    throw robix::DiagnosticFailure(error("Flow002", "Duplicate loop binding", indexName));
                expect("In");
            }
            auto start = typedValue("Int32");
            if (range) {
                inclusive = token == "..=";
                expect(inclusive ? "..=" : "..<");
                limit = typedValue("Int32");
            }
            expect(")");
            remaining = reserveEntry("i32");
            storeValue(start, remaining);
        }
        instructions += "  br label %" + (postTest || infinite ? body : test) + "\n";
        Value predicate;
        if (!postTest && !infinite) {
            instructions += test + ":\n";
            if (counted || range) {
                const auto current = loadValue("Int32", remaining);
                if (range) {
                    predicate = orderComparison(inclusive ? "<=" : "<", current, limit);
                    locals.emplace(indexName, current);
                } else predicate = orderComparison(">", current, {"Int32", "0"});
            } else {
                expect("(");
                predicate = typedValue("Bool");
                expect(")");
            }
            instructions += "  br i1 " + predicate.operand + ", label %" + body + ", label %" + end + "\n";
        }
        instructions += body + ":\n  ; robix.loop.begin\n";
        loopTargets.push_back({counted || range ? step : infinite ? body : test, end, allocations.size()});
        applyNarrowing(predicate);
        const bool bodyEnds = scopedBlock(resultType);
        const bool breaks = loopTargets.back().breaks;
        const bool continues = loopTargets.back().continues;
        loopTargets.pop_back();
        locals = outside;
        instructions += "  ; robix.loop.end\n";
        if (!bodyEnds) instructions += "  br label %" + (counted || range ? step : infinite ? body : test) + "\n";
        if (counted || range) {
            instructions += step + ":\n";
            const auto current = loadValue("Int32", remaining);
            if (range && inclusive) {
                const auto last = equalValues(current, limit);
                const auto increment = "loopIncrement" + id;
                instructions += "  br i1 " + last.operand + ", label %" + end + ", label %" + increment + "\n" + increment + ":\n";
            }
            const auto next = emit(std::string(counted ? "sub" : "add") + " i32 " + current.operand + ", 1");
            storeValue({"Int32", next}, remaining);
            instructions += "  br label %" + test + "\n";
        } else if (postTest) {
            expect("While"); expect("(");
            instructions += test + ":\n";
            const auto again = typedValue("Bool");
            expect(")"); expect(";");
            instructions += "  br i1 " + again.operand + ", label %" + body + ", label %" + end + "\n";
        }
        if (infinite && !breaks) return true;
        instructions += end + ":\n";
        if (postTest && bodyEnds && !breaks && !continues) {
            instructions += "  unreachable\n";
            return true;
        }
        return false;
    }

    bool statement(const std::string& resultType) {
        if (token == "Try") { tryStatement(resultType); return false; }
        if (token == "Report") {
            const auto site = sourceSpan();
            advance();
            const auto code = dottedName();
            expect(";");
            const auto found = packageDiagnostics.find(code);
            if (found == packageDiagnostics.end())
                throw robix::DiagnosticFailure(error("Package001", "Unknown package diagnostic", "unknown diagnostic " + code));
            auto issue = found->second;
            issue.related.push_back({"Diagnostic declared by package", issue.span});
            issue.span = site;
            report(issue);
            return false;
        }
        if (token == "Asm") throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        if (token == "Async" || token == "Await")
            throw std::runtime_error(token + " syntax requires its execution feature");
        const auto extension = statementSyntax.find(syntaxKey(token));
        if (extension != statementSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { return statement(resultType); });
        if (token == "If") return conditionalStatement(resultType);
        if (token == "While" || token == "RangeLoop" || token == "CountedLoop" ||
            token == "InfiniteLoop" || token == "PostTestLoop") return loopStatement(resultType);
        if (token == "BufferWrite") {
            advance();
            expect("(");
            const auto address = bufferElement();
            expect(",");
            const auto data = typedValue("Int32");
            expect(")"); expect(";");
            storeValue(data, address);
            return false;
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
                            ", ptr " + found->second.operand + ", align 1\n";
            return false;
        }
        if (token == "DropShared") {
            advance();
            expect("(");
            auto& item = handle(identifier(), "shared");
            requireCurrentScope(item);
            expect(")"); expect(";");
            releaseAllocation(item);
            item.address.clear();
            return false;
        }
        if (token == "Release" || token == "WriteCell") {
            const bool release = token == "Release";
            const auto site = sourceSpan();
            advance();
            expect("(");
            auto& item = liveAllocation(identifier());
            if (release) {
                requireCurrentScope(item);
                if (!item.manual) throw std::runtime_error("Release requires a manual allocation");
                releaseAllocation(item);
                item.address.clear();
                item.ownershipTrace.push_back({"Ownership released here", site});
            } else {
                checkCellBorrow(item.name, true);
                expect(",");
                const auto data = typedValue("Int32");
                storeValue(data, item.address, 1);
            }
            expect(")"); expect(";");
            return false;
        }
        if (token == "Unsafe") {
            if (!loading.empty() || !packageScope.empty()) throw std::runtime_error("managed packages cannot use raw Unsafe operations");
            advance();
            expect("(");
            if (token == "Asm") {
                inlineAssembly(true);
                expect(")"); expect(";");
                return false;
            }
            if (external.count(token)) {
                if (foreignCall(true).type != "Void")
                    throw std::runtime_error("Unsafe statement requires a Void call");
                expect(")"); expect(";");
                return false;
            }
            static const std::set<std::string> operations = {"Store", "DeviceStore", "AtomicStore", "MemoryBarrier", "SimdAdd4"};
            if (!operations.count(token)) throw std::runtime_error("expected a supported Unsafe statement");
            const auto operation = token;
            rawStatement(operation);
            expect(")"); expect(";");
            return false;
        }
        if (voidCallAtCursor()) {
            if (primary(true).type != "Void") throw std::runtime_error("expected a Void call");
            expect(";");
            return false;
        }
        if (token == "Let") {
            advance();
            const auto name = identifier();
            if (locals.count(name) || allocation(name)) throw std::runtime_error("duplicate local '" + name + "'");
            expect("=");
            if (allocationInitializer(token))
                throw std::runtime_error("allocation initializers require an inferred immutable Var");
            const auto initial = value();
            expect(";");
            defineLet(name, initial);
            return false;
        }
        if (locals.count(token) && isLet(locals.at(token))) {
            const auto name = identifier();
            expect("=");
            const auto replacement = value();
            expect(";");
            assignLet(locals.at(name), replacement, false);
            return false;
        }
        if (mutableSlots.count(token)) {
            const auto name = identifier();
            checkBorrow(name, token == ".");
            if (token == ".") {
                assignField(name);
                return false;
            }
            if (!assignmentOperator(token)) expect("=");
            const auto op = token;
            const auto& type = locals.at(name).type;
            const auto& slot = mutableSlots.at(name);
            advance();
            if (op == "?" "?=") {
                assignIfAbsent(type, slot);
                return false;
            }
            const auto prior = op == "=" ? Value{} : loadValue(type, slot);
            auto data = typedValue(type);
            expect(";");
            if (op != "=") data = applyCompound(op, prior, data);
            storeValue(data, slot);
            return false;
        }
        if (allocation(token))
            throw std::runtime_error("cannot reassign ownership binding '" + token + "'");
        if (immutableAssignment()) {
            const bool local = locals.count(token);
            auto issue = error(local ? "Binding002" : "Binding003", "Cannot assign to an immutable binding",
                               local ? "the binding '" + token + "' is immutable" : "'" + token + "' is a compile-time constant");
            if (local) issue.suggestion = "Use Mut Var for a binding that needs reassignment.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        const bool writable = token == "Mut";
        if (writable) advance();
        expect("Var");
        const auto name = identifier();
        std::string declared;
        if (token == ":") { advance(); declared = type(false, false, false, true); }
        if (token == ";" || token == ",") {
            auto issue = error("Binding001", "Variable declaration requires one initialized binding",
                               token == ";" ? "declare '" + name + "' with an initializer" : "declare each variable separately");
            issue.suggestion = "Use Var name = value; or Var name: Type = value;.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        expect("=");
        if (locals.count(name) || allocation(name))
            throw std::runtime_error("duplicate local '" + name + "'");
        if (allocationInitializer(token)) {
            if (writable || !declared.empty())
                throw std::runtime_error("allocation bindings require an inferred immutable Var");
            const auto origin = sourceSpan();
            initializeAllocation(name);
            auto* item = allocation(name);
            if (item && item->ownershipTrace.empty()) item->origin = origin;
            expect(";");
            return false;
        }
        const bool newBorrow = token == "MutRef" || token == "MutBorrowCell";
        auto initial = declared.empty() ? concreteValue(value()) : typedValue(declared);
        if (token == ",") {
            auto issue = error("Binding001", "Variable declaration requires one initialized binding", "declare each variable separately");
            issue.suggestion = "End this declaration with ';' and start a new Var declaration.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        initial.narrowedBinding.clear();
        initial.narrowedType.clear();
        if (name == inspectSession && activeFunction == "Main")
            std::cerr << "SessionType " << initial.type << '\n';
        if (classes.count(initial.type) && classes.at(initial.type).destructor) {
            if (!initial.freshOwner || writable || !declared.empty())
                throw std::runtime_error("destructible objects require a fresh immutable local owner");
            trackAllocation({name, initial.operand, false,
                                   "call void @" + initial.type + ".$destructor(" +
                                   irType(initial.type) + " " + initial.operand + ")"}, initial.type);
            locals.emplace(name, Value{initial.type, initial.operand});
            expect(";");
            return false;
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
            const auto slot = reserveEntry(irType(initial.type));
            instructions += "  store " + irType(initial.type) + " " + initial.operand +
                            ", ptr " + slot + "\n";
            mutableSlots.emplace(name, slot);
        }
        return false;
    }

    uint64_t positiveBudget() {
        if (token.empty() || token.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("memory budget requires a positive byte count");
        const auto budget = std::stoull(token);
        advance();
        if (!budget) throw std::runtime_error("memory budget requires a positive byte count");
        return budget;
    }

    void assignField(const std::string& binding) {
        expect(".");
        auto field = identifier();
        const auto selected = field;
        const auto& object = locals.at(binding);
        const auto type = classes.find(object.type);
        if (type == classes.end())
            throw robix::DiagnosticFailure(error("Class001", "Invalid field assignment receiver", object.type));
        const auto& fields = type->second.fields;
        const Method* property = nullptr;
        if (const auto accessor = type->second.methods.find(field); accessor != type->second.methods.end()) {
            const auto& method = accessor->second;
            if (!method.property || method.setterField.empty())
                throw robix::DiagnosticFailure(error("Property001", "Member is read-only", field));
            checkAccess(method.owner, method.setterAccess);
            property = &method;
            field = method.setterField;
        }
        const auto member = std::find_if(fields.begin(), fields.end(), [&](const Field& entry) { return entry.name == field; });
        if (member == fields.end() || !member->writable)
            throw robix::DiagnosticFailure(error("Class001", "Field is unavailable for assignment", field));
        if (!property) checkFieldAccess(object.type, *member);
        if (!assignmentOperator(token)) expect("=");
        const auto op = token;
        if (op == "?" "?=")
            throw robix::DiagnosticFailure(error("Null001", "Invalid coalescing assignment", "coalescing assignment requires a mutable local binding"));
        advance();
        const auto address = emit("getelementptr " + irType(object.type) + ", ptr " + mutableSlots.at(binding) +
                                  ", i32 0, i32 " + std::to_string(std::distance(fields.begin(), member)));
        const auto alignment = type->second.packed ? 1 : 0;
        Value prior;
        if (op != "=") {
            if (property) {
                checkAccess(property->owner, property->access);
                const auto receiver = loadValue(object.type, mutableSlots.at(binding));
                const auto projected = asBase(receiver, property->owner);
                prior = {member->type, emit("call " + irType(member->type) + " @" + property->owner +
                    "." + selected + "(" + irType(property->owner) + " " + projected + ")")};
            } else prior = loadValue(member->type, address, alignment);
        }
        auto assigned = typedValue(member->type);
        expect(";");
        if (op != "=") assigned = applyCompound(op, prior, assigned);
        storeValue(assigned, address, alignment);
    }

    void growthDeclaration(bool package) {
        const auto directive = token;
        advance();
        const auto name = referenceName(identifier());
        if (!packageScope.empty() && owningPackage(name) != owningPackage(packageScope))
            throw std::runtime_error("managed packages can constrain only their own declarations");
        expect("=");
        if (directive == "MemoryBudget") {
            const auto budget = positiveBudget();
            const auto target = classes.count(name) ? name : symbol(name);
            if (!localMemoryBudgets.emplace(target, budget).second)
                throw std::runtime_error("duplicate memory budget for " + name);
        } else if (directive == "MemoryEffect") {
            expect("NoAllocation");
            if (!functions.count(name) || external.count(name))
                throw std::runtime_error("memory effect requires a defined Robix function");
            if (!noAllocationContracts.insert(symbol(name)).second)
                throw std::runtime_error("duplicate memory effect for " + name);
        } else {
            static const std::set<std::string> kinds = {
                "Collection", "Cache", "Queue", "Task", "Thread", "File", "Socket", "NativeHandle"
            };
            const auto kind = token;
            if (package || !external.count(name) || !kinds.count(kind))
                throw std::runtime_error("GrowthRisk requires a foreign function and a resource category");
            advance();
            if (!growthRisks.emplace(symbol(name), kind).second)
                throw std::runtime_error("duplicate growth risk for " + name);
        }
        expect(";");
    }

    void declarations(bool package) {
        while (token == "Import") importPackage();
        if (!activePackage.empty()) packageFragments();
        while (!token.empty()) declaration(package);
    }

    void interruptDeclaration(bool package) {
#if !defined(_M_X64) && !defined(__x86_64__)
        throw std::runtime_error("Interrupt requires an x86-64 target");
#endif
        if (package || !freestanding)
            throw std::runtime_error("Interrupt requires a freestanding application");
        requireHardware("Interrupt");
        expect("Interrupt"); expect("Function");
        const auto name = identifier();
        if (name == "Main" || unavailable(name))
            throw std::runtime_error("unavailable interrupt handler name");
        expect("(");
        const auto parameter = identifier();
        expect(":"); expect("Ptr"); expect(")"); expect(":"); expect("Void"); expect("{");
        locals.emplace(parameter, Value{"Ptr", "%frame"});
        while (token == "Unsafe") {
            advance(); expect("(");
            const auto operation = token;
            if (operation != "Store" && operation != "DeviceStore")
                throw std::runtime_error("interrupt handlers support only volatile stores");
            rawStatement(operation);
            expect(")"); expect(";");
        }
        expect("Return"); expect(";"); expect("}");
        if (instructions.lower().find("call ") != std::string::npos || !entryStorage.empty())
            throw std::runtime_error("interrupt handlers cannot call functions, trap, or reserve storage");
        if (interruptHandlers.empty())
            definitions += "%robix.interrupt.frame = type { i64, i64, i64, i64, i64 }\n";
        interruptHandlers.insert(name);
        definitions += "define x86_intrcc void @Robix." + name +
                       "(ptr byval(%robix.interrupt.frame) %frame) noimplicitfloat noredzone nounwind {\n" +
                       instructions.lower() + "  ret void\n}\n";
        instructions.clear();
        locals.clear();
    }

    void dmaDeclaration(bool package) {
        if (package) throw std::runtime_error("DMA contracts belong to the application");
        requireHardware("DmaContract");
        expect("DmaContract");
        const auto name = identifier();
        if (unavailable(name)) throw std::runtime_error("unavailable DMA contract name");
        expect("=");
        const auto callback = identifier();
        const auto found = functions.find(callback);
        if (found == functions.end() || !unsafeExternals.count(callback) || callingConventions.count(callback) ||
            found->second.parameters != std::vector<std::string>{"Ptr", "USize", "Int32"} ||
            found->second.result != "Bool")
            throw std::runtime_error("DMA contract requires Unsafe Extern Function(Ptr, USize, Int32): Bool");
        expect(",");
        static const std::map<std::string, unsigned> directions = {
            {"ToDevice", 1}, {"FromDevice", 2}, {"Bidirectional", 3}
        };
        const auto direction = directions.find(token);
        if (direction == directions.end()) throw std::runtime_error("invalid DMA direction");
        advance(); expect(";");
        dmaContracts.emplace(name, std::make_pair(callback, direction->second));
    }

    bool beginsUnsafeCall() const {
        const auto next = source.find_first_not_of(" \t\r\n\f\v", position);
        return next != std::string::npos && source[next] == '(';
    }

    static bool validExitPlatform(const std::string& platform) {
#ifdef _WIN32
        return platform.empty() || platform == "Windows";
#else
        return platform.empty() || platform == "Posix";
#endif
    }

    bool exitCodeType(const std::string& name) const {
        return name == "ExitCode" && (coreImported || !exitCatalogs.empty());
    }

    void warnIntegerExit(const robix::SourceSpan& site) const {
        auto issue = error("Exit001", "Raw application exit status", "hosted application returns an Int32 status");
        issue.severity = robix::Severity::Warning;
        issue.span = site;
        issue.suggestion = "Return ExitCode from Main and use a named status from Robix.Core or an ExitCatalog.";
        report(issue);
    }

    void checkExitTypeAvailability() const {
        if (!exitCodeType("ExitCode") && unavailable("ExitCode"))
            throw std::runtime_error("the application has already declared a name that conflicts with ExitCode");
    }

    void declareExitLayout() {
        if (exitLayoutDeclared) return;
        exitLayoutDeclared = true;
        definitions += "%robix.exit = type { i32, ptr, ptr }\n";
    }

    void importCore() {
        if (coreImported) return;
        checkExitTypeAvailability();
        coreImported = true;
        for (const auto& code : robix::coreExitCodes)
            exitEntries.emplace("ExitCode." + std::string(code.name), ExitEntry{code.code, code.name, code.message, {}});
    }

    std::string exitMessage() {
        if (token.size() < 2 || token.front() != '"' || token.size() > 514)
            throw robix::DiagnosticFailure(error("Exit003", "Invalid exit message",
                                                "expected an ASCII string of at most 512 characters"));
        auto message = decodedLiteral(token);
        advance();
        return message;
    }

    void exitCatalog() {
        advance();
        const auto catalog = identifier();
        if (catalog == "ExitCode" || unavailable(catalog)) throw std::runtime_error("unavailable exit catalog name " + catalog);
        checkExitTypeAvailability();
        exitCatalogs.insert(catalog);
        expect("{");
        if (token == "}") throw std::runtime_error("exit catalog requires at least one entry");
        while (token != "}") {
            const auto site = sourceSpan();
            const auto name = identifier();
            expect("=");
            std::string platform;
            if (token == "Windows" || token == "Posix") {
                platform = token;
                advance();
                expect("(");
            }
            const auto minimum = platform.empty() ? RobixExitFirstCustom : RobixExitLastPortable + 1;
            const uint64_t maximum = platform.empty() ? RobixExitLastPortable : platform == "Posix" ? 255u : UINT32_MAX;
            const auto validNumber = !token.empty() && token.size() <= 10 &&
                                     token.find_first_not_of("0123456789") == std::string::npos;
            const auto number = validNumber ? std::stoull(token) : 0;
            if (!validNumber || number < static_cast<uint64_t>(minimum) || number > maximum) {
                auto issue = error("Exit003", "Invalid exit status", "expected a status in the configured exit-code range");
                issue.expected = std::to_string(minimum) + ".." + std::to_string(maximum);
                issue.actual = validNumber ? token : "non-numeric status";
                throw robix::DiagnosticFailure(std::move(issue));
            }
            advance();
            if (!platform.empty()) expect(")");
            expect(",");
            auto message = exitMessage();
            const auto code = static_cast<uint32_t>(number);
            const auto inserted = exitNumbers.emplace(std::make_pair(platform, code), site);
            if (!inserted.second) {
                auto issue = error("Exit006", "Duplicate exit status", "numeric status " + std::to_string(code) + " is already declared");
                issue.span = site;
                issue.related.push_back({"Original exit code declared here", inserted.first->second});
                throw robix::DiagnosticFailure(std::move(issue));
            }
            if (!exitEntries.emplace(catalog + "." + name, ExitEntry{code, name, message, platform}).second)
                throw std::runtime_error("duplicate exit code " + catalog + "." + name);
            expect(";");
        }
        expect("}");
    }

    void customizeExitMessage(bool package) {
        if (package) throw std::runtime_error("exit message overrides belong to the application");
        advance();
        const auto catalog = identifier();
        expect(".");
        const auto code = catalog + "." + identifier();
        const auto found = exitEntries.find(code);
        if (found == exitEntries.end() || found->second.customized)
            throw std::runtime_error("invalid or duplicate exit message override for " + code);
        expect("=");
        found->second.message = exitMessage();
        found->second.customized = true;
        expect(";");
    }

    void emitExitCodes(bool library) {
        const bool typedMain = !library && functions.count("Main") && exitCodeType(functions.at("Main").result);
        if (exitLayoutDeclared || typedMain) {
            declareExitLayout();
            for (const auto& [key, code] : exitEntries) {
                if (!validExitPlatform(code.platform)) continue;
                const auto name = diagnosticConstant(code.name);
                const auto message = diagnosticConstant(code.message);
                definitions += "@robix.code." + key + " = internal constant %robix.exit { i32 " +
                               std::to_string(code.code) + ", ptr " + name + ", ptr " + message + " }\n";
            }
        }
        if (!typedMain) return;
        const auto settings = "i32 " + std::to_string(exitSettings);
        definitions += "declare void @rx_RobixExitStart(i32)\n"
                       "declare void @rx_RobixExit(i32, ptr, ptr, i32)\n"
                       "define i32 @main() {\n"
                       "  call void @rx_RobixExitStart(" + settings + ")\n"
                       "  %status = call ptr @Robix.Main()\n"
                       "  %code = load i32, ptr %status\n"
                       "  %nameSlot = getelementptr %robix.exit, ptr %status, i32 0, i32 1\n"
                       "  %messageSlot = getelementptr %robix.exit, ptr %status, i32 0, i32 2\n"
                       "  %name = load ptr, ptr %nameSlot\n"
                       "  %message = load ptr, ptr %messageSlot\n"
                       "  call void @rx_RobixExit(i32 %code, ptr %name, ptr %message, " + settings + ")\n"
                       "  ret i32 %code\n}\n";
        definitions += "; robix.exit.settings " + std::to_string(exitSettings) + "\n";
    }

    void emitTerminationHandler() {
        if (!terminationUsed && terminationHandler.empty()) return;
        if (!terminationHandler.empty()) {
            const auto found = functions.find(terminationHandler);
            if (found == functions.end() || external.count(terminationHandler) ||
                found->second.parameters != std::vector<std::string>{"Int32"} ||
                found->second.result != "Void" || overloads.count(terminationHandler) ||
                genericFunctions.count(terminationHandler) || constantGenerics.count(terminationHandler))
                throw std::runtime_error("TerminationHandler requires a concrete Robix Function(Int32): Void");
        }
        if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
        definitions += "define internal void @robix.terminate(i32 %status) noreturn {\n";
        if (!terminationHandler.empty())
            definitions += "  call void @" + symbol(terminationHandler) + "(i32 %status)\n";
        definitions += "  call void @llvm.trap()\n  unreachable\n}\n";
    }

    std::string packageString(const char* property) {
        if (token.size() < 3 || token.front() != '"')
            throw std::runtime_error(std::string("expected a quoted package ") + property);
        const auto value = token.substr(1, token.size() - 2);
        advance();
        return value;
    }

    void registerPackagePrefix(const std::string& name) {
        for (auto dot = name.find('.'); dot != std::string::npos; dot = name.find('.', dot + 1)) {
            const auto prefix = name.substr(0, dot);
            if (declaredPackageName(prefix)) throw std::runtime_error("package prefix conflicts with " + prefix);
            packagePrefixes.insert(prefix);
        }
        if (declaredPackageName(name)) throw std::runtime_error("package scope conflicts with " + name);
        packagePrefixes.insert(name);
    }

    void packageHeader(const std::string& name, const std::string& requested) {
        const auto site = sourceSpan();
        const auto reject = [&](const char* code, const char* title, const std::string& reason) {
            auto issue = error(code, title, reason);
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        };
        expect("Package");
        const auto declared = dottedName();
        if ((!name.empty() && declared != name) || declared.find('.') == std::string::npos || !robix::packageName(declared))
            reject("Package003", "Package identity mismatch",
                   "expected " + (name.empty() ? std::string("a qualified package name") : name) + ", found " + declared);
        expect("Version");
        const auto version = packageString("version");
        expect("Edition");
        const auto edition = packageString("edition");
        expect(";");
        robix::PackageVersion parsed;
        if (edition != "1" || !robix::PackageVersion::parse(version, parsed))
            reject("Package004", "Unsupported package metadata",
                   "packages require a canonical major.minor.patch version and Edition 1");
        if (!robix::PackageVersion::satisfies(version, requested))
            reject("Package004", "Incompatible package version", name + " " + version + " does not satisfy " + requested);
        if (packageBlocks.count(declared)) throw std::runtime_error("package identity conflicts with " + declared);
        packageVersions.emplace(declared, version);
        registerPackagePrefix(declared);
        activePackage = packageScope = declared;
        namespacedImports = true;
    }

    void packageFragments() {
        const auto& version = packageVersions.at(activePackage);
        const auto entry = std::filesystem::path(sourcePath);
        const auto parent = entry.parent_path().empty() ? std::filesystem::path(".") : entry.parent_path();
        std::set<std::string> read{entry.filename().string()};
        while (token == "Source") {
            const auto site = sourceSpan();
            advance();
            const auto filename = packageString("source filename");
            expect(";");
            const std::string stem = filename.size() > 3 ? filename.substr(0, filename.size() - 3) : "";
            const auto fail = [&](const std::string& reason) {
                auto issue = error("Package015", "Invalid package source", reason);
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            };
            if (filename != stem + ".rx" || !robix::packageName(stem) || stem.find('.') != std::string::npos ||
                !read.insert(filename).second || read.size() > 32)
                fail("expected a unique sibling .rx source filename within the 32-file package limit");
            const auto fragment = robix::findPackage(parent, stem);
            if (fragment.location.empty()) fail("cannot open package source " + filename + " with that exact spelling");
            readPackageSource(fragment.location, [&] {
                packageHeader(activePackage, version);
                while (!token.empty()) declaration(true);
            });
        }
    }

    std::string extensionName(const std::string& spelling) const {
        return activePackage.empty() ? spelling : activePackage + "." + spelling;
    }

    void checkExtensionName(const std::string& spelling) const {
        if (unavailable(extensionName(spelling)) || rx_kernel_primitive(spelling.c_str()) ||
            rx_reserved_word(spelling.c_str()) || spelling == "Syntax" || spelling == "Infix" ||
            spelling == "Extern" || spelling == "Mut" || spelling == "Is" || spelling == "As" ||
            !syntaxKey(spelling).empty())
            throw std::runtime_error("conflicting syntax name '" + spelling + "'");
    }

    void enableSyntax(ImportScope& scope, const std::string& owner, const std::set<std::string>& selection,
                      const robix::SourceSpan& site, bool explicitSyntax) {
        auto remaining = selection;
        for (const auto& [key, registered] : extensionOwners) {
            if (registered != owner) continue;
            const auto dot = key.rfind('.');
            const auto spelling = dot == std::string::npos ? key : key.substr(dot + 1);
            if (!selection.empty() && !remaining.erase(spelling)) continue;
            // Attributes introduced before explicit syntax imports remain accessible
            // through a direct ordinary import.
            if (!explicitSyntax && owner.find('.') != std::string::npos &&
                owner != "Robix.Language" && !packageAttributes.count(key)) continue;
            const auto [entry, added] = scope.syntax.emplace(spelling, key);
            if (!added && entry->second != key) {
                auto issue = error("Package011", "Ambiguous imported syntax", "conflicting syntax name '" + spelling + "'");
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
        }
        if (!remaining.empty()) {
            auto issue = error("Package013", "Unknown syntax export", owner + " does not export syntax " + *remaining.begin());
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
    }

    void importPackage() {
        const auto site = sourceSpan();
        auto reject = [&](const char* code, const char* title, const std::string& message) {
            auto issue = error(code, title, message);
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        };
        advance();
        bool syntax = false;
        if (token == "Syntax") {
            auto next = robix::lex(source, position);
            while (next.trivia()) next = robix::lex(source, next.end);
            syntax = next.start != next.end && rx_ident_start(source[next.start]);
            if (syntax) advance();
        }
        auto name = identifier();
        std::set<std::string> selection;
        bool wildcard = false;
        while (token == ".") {
            advance();
            if (token == "*" || token == "{") {
                wildcard = token == "*";
                if (wildcard) advance();
                else {
                    advance();
                    for (;;) {
                        selection.insert(syntax ? identifier() : dottedName());
                        if (token != ",") break;
                        advance();
                    }
                    expect("}");
                }
                break;
            }
            name += "." + identifier();
        }
        std::string requested, alias;
        if (token == "Version") { advance(); requested = packageString("version requirement"); }
        if (token == "As") { advance(); alias = identifier(); }
        expect(";");
        const bool qualified = name.find('.') != std::string::npos;
        if (!robix::packageName(name))
            reject("Package010", "Invalid import", "each package name segment must start with an ASCII letter");
        if ((!activePackage.empty() || !requested.empty() || wildcard || !selection.empty() || !alias.empty()) && !qualified)
            reject("Package010", "Invalid import", "managed imports and import modifiers require a qualified package name");
        if ((syntax && (wildcard || !alias.empty())) || (!alias.empty() && (wildcard || !selection.empty())))
            reject("Package010", "Invalid import", "syntax imports accept selectors, and aliases require an ordinary import");

        const auto caller = importOwner();
        if (name == activePackage || loading.count(name)) {
            std::string cycle;
            for (const auto& entry : importStack) cycle += entry + " -> ";
            reject("Package014", "Cyclic package import", "cyclic import: " + cycle + name);
        }
        if (!loaded.count(name)) loadPackage(name, requested, site);
        if (!requested.empty() && !robix::PackageVersion::satisfies(packageVersions.at(name), requested))
            reject("Package004", "Incompatible package version", name + " does not satisfy " + requested);

        auto& scope = imports[caller];
        if (syntax) {
            enableSyntax(scope, name, selection, site, true);
            return;
        }
        scope.packages.insert(name);
        if (!alias.empty()) {
            if (rx_kernel_primitive(alias.c_str()) || exitCodeType(alias))
                reject("Package011", "Conflicting import alias", alias + " conflicts with a kernel or standard type name");
            const auto [entry, added] = scope.aliases.emplace(alias, name);
            if (!added && entry->second != name)
                reject("Package011", "Conflicting import alias", alias + " already refers to " + entry->second);
        } else if (wildcard) {
            scope.wildcards.insert(name);
        } else if (!selection.empty()) {
            for (const auto& member : selection) {
                const auto full = name + "." + member;
                if (!exportedPackageName(name, full))
                    reject("Package012", "Unavailable package symbol", full + " is not an exported declaration");
                scope.selected[full.substr(full.rfind('.') + 1)].insert(full);
            }
        } else {
            scope.qualified.insert(name);
            enableSyntax(scope, name, {}, site, false);
        }
    }

    template<class Parse>
    void readPackageSource(const std::filesystem::path& path, Parse parse) {
        constexpr size_t limit = 1024 * 1024;
        if (std::filesystem::file_size(path) > limit)
            throw std::runtime_error("package source exceeds one MiB: " + path.string());
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open package source " + path.string());
        verifiedSources.insert(path.generic_string());
        auto savedSource = std::move(source);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        auto savedPath = std::move(sourcePath);
        sourcePath = path.string();
        source.resize(limit + 1);
        file.read(source.data(), static_cast<std::streamsize>(source.size()));
        source.resize(static_cast<size_t>(file.gcount()));
        if (file.bad() || source.size() > limit) throw std::runtime_error("cannot read bounded package source: " + sourcePath);
        importedBytes += source.size();
        if (importedBytes > 8 * limit) throw std::runtime_error("package input budget exceeds eight MiB");
        prepareSource();
        parse();
        source = std::move(savedSource);
        token = std::move(savedToken);
        position = savedPosition;
        tokenStart = savedStart;
        sourcePath = std::move(savedPath);
    }

    void loadPackage(const std::string& name, const std::string& requested, const robix::SourceSpan& site) {
        if (loading.size() >= 32 || loaded.size() + loading.size() >= 128)
            throw std::runtime_error("package import budget exceeds 32 nested or 128 total imports");
        loading.insert(name);
        importStack.push_back(name);
        const auto found = robix::findPackage(name.rfind("Robix.", 0) == 0 ? standardPackages : packageRoot, name);
        if (found.location.empty() && found.caseMatch.empty() && name == "Robix.Core") {
            importCore();
            packageVersions.emplace(name, "1.0.0");
            registerPackagePrefix(name);
        } else {
            if (!found.caseMatch.empty())
                report({robix::Severity::Warning, {}, "03.18", "import '" + name + "' differs in case from " + found.caseMatch,
                        "Import spelling", found.caseMatch, name, "Use the exact package filename.", site});
            if (found.location.empty()) {
                auto issue = error("Package005", "Package not found", "cannot open package " + name + " with that exact spelling");
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            auto savedScope = std::exchange(packageScope, {});
            auto savedPackage = std::exchange(activePackage, {});
            auto savedLegacy = std::exchange(legacyPackage, {});
            const bool savedModule = std::exchange(inPackageModule, false);
            readPackageSource(found.location, [&] {
                if (name.find('.') != std::string::npos) packageHeader(name, requested);
                else legacyPackage = name;
                if (name == "Robix.Core") importCore();
                declarations(true);
            });
            packageScope = std::move(savedScope);
            activePackage = std::move(savedPackage);
            legacyPackage = std::move(savedLegacy);
            inPackageModule = savedModule;
        }
        loading.erase(name);
        importStack.pop_back();
        loaded.insert(name);
    }
    void packageBlock() {
        const bool module = token == "Module";
        advance();
        if (activePackage.empty() || inPackageModule || std::count(packageScope.begin(), packageScope.end(), '.') >= 32)
            throw std::runtime_error("Namespace and Module blocks belong to managed packages and modules cannot contain further blocks");
        const auto leaf = identifier();
        const auto qualified = declarationName(leaf);
        if (unavailable(qualified) || !packageBlocks.insert(qualified).second)
            throw std::runtime_error("duplicate package namespace or module " + qualified);
        registerPackagePrefix(qualified);
        const auto outer = packageScope;
        packageScope = qualified;
        inPackageModule = module;
        expect("{");
        while (!token.empty() && token != "}") declaration(true);
        expect("}");
        packageScope = outer;
        inPackageModule = false;
    }

    void requireExtensionContract() {
        if (activePackage.empty()) return;
        auto& policy = packageExtensions[activePackage];
        if (!policy.contracted)
            throw robix::DiagnosticFailure(error("Package006", "Missing extension contract",
                                                "declare Extension Contract(NoAllocation, NoOwnership) before registering extensions"));
        if (++policy.registrations > 128) throw std::runtime_error("package extension limit exceeds 128");
    }

    void extensionPolicy() {
        if (activePackage.empty() || packageScope != activePackage)
            throw std::runtime_error("extension policy belongs at the managed package root");
        advance();
        auto& policy = packageExtensions[activePackage];
        if (token == "Contract") {
            if (policy.contracted) throw std::runtime_error("duplicate package extension contract");
            advance();
            expect("("); expect("NoAllocation"); expect(","); expect("NoOwnership"); expect(")"); expect(";");
            policy.contracted = true;
            return;
        }
        expect("Privileged"); expect(";");
        if (!trustedPackages.count(activePackage))
            throw robix::DiagnosticFailure(error("Package007", "Untrusted privileged extension",
                                                "select --TrustPackage " + activePackage + " to use this package's privileged validators"));
        if (policy.privileged) throw std::runtime_error("duplicate package privilege declaration");
        policy.privileged = true;
    }

    void verifyExtensionFunction(const std::string& name, const Signature& signature) {
        static const std::set<std::string> scalarTypes{"Bool", "Char", "Float32", "Float64"};
        const auto scalar = [](const std::string& type) { return integerWidth(type) || scalarTypes.count(type); };
        if (!scalar(signature.result) || !signature.thrown.empty() ||
            !std::all_of(signature.parameters.begin(), signature.parameters.end(), scalar))
            throw robix::DiagnosticFailure(error("Package008", "Extension ownership contract violated",
                                                "extension operators and function aliases require value-only scalar signatures"));
        noAllocationContracts.insert(symbol(name));
    }

    void registerValidator() {
        requireExtensionContract();
        advance();
        const auto name = activePackage + "." + identifier();
        expect("=");
        Validator rule{token};
        advance();
        if (rule.check == "StackLimit") {
            if (!packageExtensions.at(activePackage).privileged)
                throw robix::DiagnosticFailure(error("Package007", "Privileged validator", "StackLimit requires trusted Extension Privileged"));
            expect("(");
            rule.limit = positiveBudget();
            expect(")");
        } else if (rule.check != "NoAllocation" && rule.check != "ReturnsBool")
            throw std::runtime_error("unsupported declarative validator " + rule.check);
        expect(";");
        if (!packageValidators.emplace(name, std::move(rule)).second)
            throw std::runtime_error("duplicate package validator " + name);
    }

    void registerAttribute() {
        requireExtensionContract();
        advance();
        const auto spelling = identifier();
        checkExtensionName(spelling);
        if (spelling == "SuppressSafety" || spelling == "Unchecked" || spelling == "ExternalName")
            throw std::runtime_error("unavailable package attribute " + spelling);
        const auto name = extensionName(spelling);
        expect("=");
        const auto validator = activePackage + "." + identifier();
        expect(";");
        if (!packageValidators.count(validator)) throw std::runtime_error("unknown package validator " + validator);
        packageAttributes.emplace(name, packageValidators.at(validator));
        extensionOwners.emplace(name, activePackage);
    }

    void privatePackageDeclaration() {
        if (activePackage.empty())
            throw robix::DiagnosticFailure(error("Package012", "Invalid visibility modifier", "Private requires a managed package declaration"));
        advance();
        if (token != "Function" && token != "Const" && token != "Class" && token != "Struct" &&
            token != "Enum" && token != "Interface" && token != "Type")
            throw robix::DiagnosticFailure(error("Package012", "Invalid visibility modifier", "Private requires a value or type declaration"));
        const auto kind = token;
        const auto start = tokenStart, end = position;
        advance();
        if (kind == "Const" && token == "Function") advance();
        privateNames.insert(declarationName(identifier()));
        token = kind;
        tokenStart = start;
        position = end;
        declaration(true);
    }

    void declaration(bool package) {
        if (token == "Import" || token == "Source")
            throw robix::DiagnosticFailure(error("Package010", "Misplaced package directive",
                                                "put imports before source directives and declarations at the start of the entry file"));
        if (token == "Private") return privatePackageDeclaration();
        if (token == "Public") {
            if (activePackage.empty())
                throw robix::DiagnosticFailure(error("Package012", "Invalid visibility modifier", "Public requires a managed package declaration"));
            advance();
            if (token == "Function") return functionDeclaration(true);
            if (token == "Class" || token == "Struct" || token == "Abstract" || token == "Sealed" || token == "Packed")
                return classDeclaration();
            throw robix::DiagnosticFailure(error("Package012", "Invalid visibility modifier", "explicit Public requires a function or aggregate declaration"));
        }
        const auto extension = declarationSyntax.find(syntaxKey(token));
        if (extension != declarationSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { declaration(package); });
        if (token == "Type") {
            advance();
            const auto name = declarationName(identifier());
            if (unavailable(name)) throw std::runtime_error("unavailable type alias '" + name + "'");
            expect("=");
            auto target = type(true, true, true, false, true);
            if (privateNames.count(target) && !privateNames.count(name))
                throw robix::DiagnosticFailure(error("Type004", "Public alias of a private type", "declare the alias Private"));
            expect(";");
            typeAliases.emplace(name, std::move(target));
            return;
        }
        if (token == "[") {
            const auto site = sourceSpan();
            advance();
            const auto attribute = identifier();
            if (attribute == "SuppressSafety" || attribute == "Unchecked") {
                auto issue = error("Safety001", "Mandatory safety verification",
                                   "mandatory safety verification cannot be suppressed");
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            expect("]");
            const auto key = syntaxKey(attribute);
            if (packageAttributes.count(key)) {
                if (token != "Function" && token != "[")
                    throw std::runtime_error("package attribute requires a Robix function");
                appliedAttributes.push_back(key);
            } else if (!appliedAttributes.empty() && token != "Function" && token != "[")
                throw std::runtime_error("package attribute requires a Robix function");
            if (token != "Class" && token != "Struct" && token != "Interface" &&
                token != "Abstract" && token != "Sealed" && token != "Packed" && token != "Enum" &&
                token != "Function" && token != "Const" && token != "Extern" && token != "[")
                throw std::runtime_error("attribute requires a declaration");
        } else if (token == "Namespace" || token == "Module") packageBlock();
        else if (token == "Extension") extensionPolicy();
        else if (!activePackage.empty() && token == "Validator") registerValidator();
        else if (!activePackage.empty() && token == "Attribute") registerAttribute();
        else if (token == "ExitCatalog") exitCatalog();
        else if (token == "ExitMessage") customizeExitMessage(package);
        else if (token == "TerminationHandler") {
            if (!freestanding || package || !terminationHandler.empty())
                throw std::runtime_error("TerminationHandler requires one application-level freestanding handler");
            advance();
            terminationHandler = identifier();
            expect(";");
        }
        else if (token == "Interface") interfaceDeclaration();
        else if (token == "Section") {
            if (package) throw std::runtime_error("executable section placement belongs to the application");
            advance();
            const auto function = identifier();
            if ((!functions.count(function) && !interruptHandlers.count(function)) || external.count(function))
                throw std::runtime_error("Section requires a defined function");
            expect("=");
            const auto section = token;
            if (section.size() < 3 || section.front() != '"' ||
                section.substr(1, section.size()-2).find_first_not_of(
                    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos)
                throw std::runtime_error("invalid executable section name");
            advance(); expect(";");
            if (!executableSections.emplace(symbol(function), section).second)
                throw std::runtime_error("function already has an executable section");
        }
        else if (token == "Permit") {
            if (package) throw std::runtime_error("hardware permission must be granted by the application");
            advance();
            expect("Hardware"); expect(";");
            hardwarePermission = true;
        }
        else if (token == "Enum") enumDeclaration();
        else if (token == "ForeignContract") {
            if (package) throw std::runtime_error("ForeignContract belongs to an application");
            advance();
            const auto function = identifier();
            if (!external.count(function) || !foreignContracts.insert(function).second)
                throw std::runtime_error("ForeignContract requires one declaration per Extern function");
            expect("=");
            const auto policy = token;
            advance();
            expect(";");
            if (policy == "ThreadSafe") {
                const auto scalar = [](const std::string& type) {
                    return integerWidth(type) || type == "Bool" || type == "Char" || type == "Float32" || type == "Float64";
                };
                const auto& signature = functions.at(function);
                if (unsafeExternals.count(function) || callingConventions.count(function) ||
                    !(signature.result == "Void" || scalar(signature.result)) ||
                    !std::all_of(signature.parameters.begin(), signature.parameters.end(), scalar))
                    throw std::runtime_error("ThreadSafe requires a scalar Extern signature using the default ABI");
                threadSafeExternals.insert(function);
            } else if (policy != "CallerSynchronized")
                throw std::runtime_error("ForeignContract requires ThreadSafe or CallerSynchronized");
        }
        else if (token == "AssemblyContract") {
            if (package || !packageScope.empty()) throw std::runtime_error("managed packages cannot register native assembly contracts");
            requireHardware("AssemblyContract");
            advance();
            const auto function = identifier();
            if (!unsafeExternals.count(function)) throw std::runtime_error("AssemblyContract requires Unsafe Extern");
            expect("=");
            const auto effects = token;
            advance();
            if (effects != "NoMemory" && effects != "ReadMemory" && effects != "WriteMemory" &&
                effects != "ReadWriteMemory") throw std::runtime_error("invalid assembly memory effect");
            expect(",");
            const auto ownership = token;
            advance(); expect(";");
            if (ownership != "NoOwnership" && ownership != "Allocates" && ownership != "Releases")
                throw std::runtime_error("invalid assembly ownership effect");
            if (ownership != "NoOwnership" && effects != "ReadWriteMemory")
                throw std::runtime_error("assembly ownership effects require ReadWriteMemory");
            if (!assemblyOwnership.emplace(function, ownership).second)
                throw std::runtime_error("duplicate assembly contract");
        }
        else if (token == "Interrupt") interruptDeclaration(package);
        else if (token == "DmaContract") dmaDeclaration(package);
        else if (token == "MemoryEffect" || token == "MemoryBudget" || token == "GrowthRisk")
            growthDeclaration(package);
        else if (token == "Unsafe" && !beginsUnsafeCall()) {
            advance();
            expect("Extern");
            functionDeclaration(package, false, true, false, true);
        }
        else if (token == "Asm") throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        else if (token == "Async" || token == "Await")
            throw std::runtime_error(token + " syntax requires its execution feature");
        else if (token == "Extern") {
            advance();
            functionDeclaration(package, false, true);
        } else if ((token == "Class" || token == "Struct" || token == "Packed" || token == "Abstract" || token == "Sealed")) classDeclaration();
        else if (token == "Allocator") {
            if (package || !packageScope.empty()) throw std::runtime_error("managed packages cannot register native allocators");
            if (allocatorMode == "None" || allocatorMode == "System")
                throw std::runtime_error("allocator policy forbids declaring an external allocator");
            advance();
            const auto name = identifier();
            if (unavailable(name)) throw std::runtime_error("unavailable allocator name");
            expect("=");
            const auto allocate = identifier();
            expect(",");
            const auto release = identifier();
            expect(";");
            if (!external.count(allocate) || !external.count(release) ||
                callingConventions.count(allocate) || callingConventions.count(release) ||
                functions.at(allocate).parameters != std::vector<std::string>{"USize"} ||
                (functions.at(allocate).result != "Ptr" && functions.at(allocate).result != "Ptr?") ||
                functions.at(release).parameters != std::vector<std::string>{"Ptr"} ||
                functions.at(release).result != "Void")
                throw std::runtime_error("Allocator requires Extern allocation and release functions with compatible signatures");
            allocators.emplace(name, std::make_pair(allocate, release));
            allocatorCallbacks.insert(allocate);
            allocatorCallbacks.insert(release);
        }
        else if (token == "Overload") {
            advance();
            functionDeclaration(package, false, false, true);
        }
        else if (token == "Function") functionDeclaration(package);
        else if (token == "Forward") {
            advance();
            functionDeclaration(package, false, false, false, false, false, true);
        }
        else if (package && token == "Diagnostic") {
            const auto site = sourceSpan();
            advance();
            const auto space = activePackage.empty() ? std::filesystem::path(sourcePath).stem().string() : activePackage;
            const auto code = space + "." + identifier();
            expect("=");
            const auto kind = token;
            robix::Severity severity;
            if (kind == "Warning") severity = robix::Severity::Warning;
            else if (kind == "Note") severity = robix::Severity::Note;
            else if (kind == "Suggestion") severity = robix::Severity::Suggestion;
            else throw robix::DiagnosticFailure(error("Package002", "Invalid diagnostic severity",
                                                     "packages may declare Warning, Note, or Suggestion"));
            advance();
            expect(",");
            if (token.size() <= 2 || token.front() != '"')
                throw std::runtime_error("expected a diagnostic explanation string");
            const auto explanation = decodedLiteral(token);
            advance();
            expect(";");
            if (!packageDiagnostics.emplace(code, robix::Diagnostic{
                    severity, {}, code, explanation, "Package diagnostic", {}, {}, {}, site}).second)
                throw std::runtime_error("duplicate package diagnostic " + code);
        }
        else if (package && token == "Syntax") {
            requireExtensionContract();
            advance();
            const auto site = sourceSpan();
            const auto spelling = identifier();
            checkExtensionName(spelling);
            const auto name = extensionName(spelling);
            expect("=");
            auto target = token;
            advance();
            target = referenceName(std::move(target));
            expect(";");
            if (target == "If" || target == "While" || target == "Mut" || target == "Var" ||
                target == "RangeLoop" || target == "CountedLoop" || target == "InfiniteLoop" || target == "PostTestLoop")
                statementSyntax.emplace(name, target);
            else if (target == "Const" || target == "Function" || target == "Struct")
                declarationSyntax.emplace(name, target);
            else if (functions.count(target) && !infixFunctions.count(target) &&
                     target != "Main" && functions.at(target).result != "Void") {
                if (!activePackage.empty()) verifyExtensionFunction(target, functions.at(target));
                expressionSyntax.emplace(name, target);
            }
            else throw std::runtime_error("unsupported syntax template '" + target + "'");
            syntaxOrigins.emplace(name, site);
            extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
        }
        else if (package && token == "Infix") {
            requireExtensionContract();
            advance();
            functionDeclaration(true, true);
        }
        else if (token == "Const") {
            advance();
            if (token == "Function") return functionDeclaration(package, false, false, false, false, true);
            auto name = declarationName(identifier());
            if (unavailable(name)) throw std::runtime_error("duplicate or reserved constant '" + name + "'");
            std::string annotation;
            if (token == ":") { advance(); annotation = type(); }
            expect("=");
            constantContext = true;
            auto initial = annotation.empty() ? value() : typedValue(annotation);
            constantContext = false;
            if (!instructions.empty() || !constantScalar(initial.type) || !literalOperand(initial))
                throw robix::DiagnosticFailure(error("Binding004", "Invalid constant initializer",
                                                    "expected a compile-time scalar expression"));
            expect(";");
            constants.emplace(name, initial);
        } else if (token == "Return" || token == "Throw" || token == "Panic" || token == "Terminate" ||
                   startsStatement() || callAtCursor("Never")) {
            if (package || !script || functions.count("Main")) {
                auto issue = error("Unit001", "Executable statement outside an entry point",
                    package ? "package initialization must use compile-time constants; place executable code in a function" :
                    functions.count("Main") ? "top-level script statements conflict with Main" :
                    "top-level executable statements require --Script");
                if (!package && !script) issue.suggestion = "Move the statement into Main or use --Script.";
                throw robix::DiagnosticFailure(std::move(issue));
            }
            scriptEntry = true;
            beginTrace("Main", runtimeDiagnostics ? sourceSpan() : robix::SourceSpan{});
            if (!statements("Int32") && !terminateWithError()) {
                if (token == "Return") returnStatement("Int32");
                else {
                    cleanup();
                    endTrace();
                    instructions += "  ret i32 0\n";
                }
            }
            expect("");
            functions.emplace("Main", Signature{{}, "Int32"});
            traceFrame.clear();
            scriptEntry = false;
            allocations.clear();
            definitions += "define i32 @main() {\n" + entryStorage + instructions.lower() + "}\n";
        } else throw std::runtime_error("unknown declaration '" + token + "'");
    }

    void loadTestSubject(const std::filesystem::path& path,
                         const std::vector<std::pair<std::string, std::string>>& associations) {
        if (!std::filesystem::is_regular_file(path) || std::filesystem::file_size(path) > 8 * 1024 * 1024)
            throw std::runtime_error("test subject requires a regular source file of at most eight MiB");
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open associated test subject");
        auto savedSource = std::move(source);
        auto savedPath = std::move(sourcePath);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        const bool savedScript = script;
        readingTestSubject = true;
        script = false;
        sourcePath = path.generic_string();
        verifiedSources.insert(sourcePath);
        source.assign(std::istreambuf_iterator<char>(file), {});
        prepareSource();
        declarations(false);
        for (const auto& [kind, name] : associations) {
            const auto dot = name.rfind('.');
            const auto owner = dot == std::string::npos ? "" : name.substr(0, dot);
            const bool known = kind == "Function" ? functions.count(name == "Main" ? "SubjectMain" : name) != 0 :
                               kind == "Class" ? classes.count(name) != 0 :
                               classes.count(owner) && classes.at(owner).methods.count(name.substr(dot + 1));
            if (!known)
                throw robix::DiagnosticFailure(error("Test001", "Unknown test association", kind + " " + name + " is not declared"));
        }
        source = std::move(savedSource);
        sourcePath = std::move(savedPath);
        token = std::move(savedToken);
        position = savedPosition;
        tokenStart = savedStart;
        script = savedScript;
        readingTestSubject = false;
    }

    void prepareSource() {
        size_t offset, width;
        if (const auto reason = rx_source_encoding(source.data(), source.size(), &offset, &width)) {
            robix::Diagnostic issue{robix::Severity::Error, {}, "Encoding001", reason, "Invalid source encoding"};
            issue.span = robix::SourceSpan::at(sourcePath, source, offset, offset + width);
            throw robix::DiagnosticFailure(std::move(issue));
        }
        rx_filename(sourcePath.c_str());
        // The naming pass is shared with the narrow self-hosted lexer. Shield
        // rich literal contents from its keyword casing recovery.
        std::string naming = source;
        for (auto next = robix::lex(source, rx_bom(source.data(), source.size()));
             next.kind != robix::TokenKind::EndOfFile; next = robix::lex(source, next.end)) {
            if (next.kind != robix::TokenKind::CharacterLiteral && next.kind != robix::TokenKind::StringLiteral &&
                next.kind != robix::TokenKind::InterpolatedStringLiteral) continue;
            for (auto offset = next.start; offset < next.end; ++offset)
                if (naming[offset] != '\n' && naming[offset] != '\r' && static_cast<unsigned char>(naming[offset]) < 0x80)
                    naming[offset] = ' ';
            naming[next.start] = '~';
        }
        const auto masked = naming;
        rx_scan_names(naming.data(), sourcePath.c_str());
        for (size_t index = 0; index < source.size(); ++index)
            if (naming[index] != masked[index]) source[index] = naming[index];
        position = rx_bom(source.data(), source.size());
        advance();
    }

public:
    Compiler(std::istream& input, std::filesystem::path packages, std::filesystem::path standard,
             std::set<std::string> trusted, const char *path, bool records, bool traces, bool warnExit, unsigned settings)
        : source(std::istreambuf_iterator<char>(input), {}), packageRoot(std::move(packages)),
          standardPackages(std::move(standard)), trustedPackages(std::move(trusted)),
          diagnosticRecords(records), runtimeDiagnostics(traces), warnRawExit(warnExit), exitSettings(settings) {
        sourcePath = path;
        prepareSource();
    }

    const std::set<std::string>& dependencies() const { return verifiedSources; }

    std::string compile(bool library, bool scriptProfile, bool freestandingProfile, uint64_t stackBudget, bool memoryReport,
                        bool strictGrowth, const std::string& inspect, const std::filesystem::path& subject,
                        const std::vector<std::pair<std::string, std::string>>& associations,
                        const std::string& allocationPolicy, bool bootstrapForeign) try {
        freestanding = freestandingProfile;
        allocatorMode = allocationPolicy;
        trustedBootstrap = bootstrapForeign;
        inspectSession = inspect;
        script = scriptProfile;
        if (!subject.empty()) loadTestSubject(subject, associations);
        if (token == "Package") {
            if (!library) throw std::runtime_error("package sources require library or verification mode");
            packageHeader({}, {});
            standalonePackage = activePackage;
            importStack.push_back(standalonePackage);
            if (activePackage == "Robix.Core") importCore();
            declarations(true);
            importStack.pop_back();
        } else declarations(false);
        if (!forwardFunctions.empty())
            throw robix::DiagnosticFailure(error("Call001", "Missing function definition", *forwardFunctions.begin()));
        if (!library && !functions.count("Main"))
            throw robix::DiagnosticFailure(error("Unit002", "Missing entry point", "missing Main function"));
        emitExitCodes(library);
        emitTerminationHandler();
        emitLetLayouts();
        if (namespacedImports) definitions += "; robix.packages\n";
        if (!executableSections.empty()) {
            std::istringstream input(definitions);
            std::string changed, line;
            while (std::getline(input, line)) {
                if (line.rfind("define ", 0) == 0) {
                    const auto begin = line.find('@') + 1;
                    const auto end = line.find('(', begin);
                    const auto match = executableSections.find(line.substr(begin, end-begin));
                    if (match != executableSections.end()) line.insert(line.rfind('{'), "section " + match->second + " ");
                }
                changed += line + "\n";
            }
            definitions = std::move(changed);
        }
        for (const auto& [function, effect] : assemblyOwnership) {
            if (effect == "NoOwnership") continue;
            if (directForeignCalls.count(function))
                throw std::runtime_error("assembly ownership callback requires a tracked Allocator: " + function);
            bool paired = false;
            for (const auto& [name, callbacks] : allocators)
                if (effect == "Allocates" ? callbacks.first == function : callbacks.second == function)
                    paired = true;
            if (!paired) throw std::runtime_error("assembly ownership effect requires a matching Allocator: " + function);
        }
        const MemoryGrowth growth(definitions);
        const auto budget = growth.verify(stackBudget, strictGrowth, localMemoryBudgets, noAllocationContracts, growthRisks);
        if (memoryReport) growth.report(std::cerr, budget, growthRisks);
        for (const auto& [function, effect] : assemblyOwnership)
            definitions += "; robix.assembly.contract " + symbol(function) + "\n";
        if (nativeHardwareUsed) definitions += "\n; robix.native.hardware\n";
        if (budget) {
            declareCleanupRuntime();
            if (llvmIntrinsics.insert("@llvm.trap").second)
                definitions += "declare void @llvm.trap()\n";
        }
        return growth.enforce(definitions, budget, freestanding);
    } catch (const robix::DiagnosticFailure&) {
        throw;
    } catch (const std::runtime_error& failure) {
        throw robix::DiagnosticFailure(error("Source001", "Invalid source", failure.what()));
    }
};

static int inspectTokens(const std::filesystem::path& path) {
    if (path.extension() != ".rx" || !std::filesystem::is_regular_file(path) ||
        std::filesystem::file_size(path) > 8 * 1024 * 1024)
        throw std::runtime_error("Tokens requires a regular .rx source file of at most eight MiB");
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open source");
    const std::string source{std::istreambuf_iterator<char>(file), {}};
    size_t offset, width;
    if (const auto reason = rx_source_encoding(source.data(), source.size(), &offset, &width)) {
        robix::Diagnostic issue{robix::Severity::Error, {}, "Encoding001", reason, "Invalid source encoding"};
        issue.span = robix::SourceSpan::at(path.string(), source, offset, offset + width);
        issue.print(std::cerr);
        return 1;
    }
    offset = rx_bom(source.data(), source.size());
    int status = 0;
    for (size_t count = 0; count <= 500000; ++count) {
        const auto next = robix::lex(source, offset);
        std::cout << "{\"Kind\":" << robix::jsonString(robix::tokenKindName(next.kind))
                  << ",\"ByteStart\":" << next.start << ",\"ByteEnd\":" << next.end
                  << ",\"Text\":" << robix::jsonString(robix::redact(source.substr(next.start, next.end - next.start)));
        if (next.code) {
            status = 1;
            std::cout << ",\"Code\":" << robix::jsonString(next.code) << ",\"Message\":" << robix::jsonString(next.message);
        }
        std::cout << "}\n";
        if (next.kind == robix::TokenKind::EndOfFile) return status;
        offset = next.end;
    }
    std::cerr << "error [Syntax004] lexical token limit exhausted\n";
    return 1;
}

static void printKeywords() {
    const auto write = [](const char* word, const char* category, const char* status) {
        std::cout << "{\"Word\":" << robix::jsonString(word) << ",\"Category\":" << robix::jsonString(category)
                  << ",\"Status\":" << robix::jsonString(status) << "}\n";
    };
#define RX_PRINT_ACTIVE(word) write(#word, "Reserved", "Active");
#define RX_PRINT_STAGED(word) write(#word, "Reserved", "Staged");
#define RX_PRINT_CONTEXTUAL(word) write(#word, "Contextual", "GrammarPosition");
#define RX_PRINT_STAGED_CONTEXTUAL(word) write(#word, "Contextual", "Staged");
    RX_ACTIVE_RESERVED_WORDS(RX_PRINT_ACTIVE)
    RX_STAGED_RESERVED_WORDS(RX_PRINT_STAGED)
    RX_ACTIVE_CONTEXTUAL_WORDS(RX_PRINT_CONTEXTUAL)
    RX_STAGED_CONTEXTUAL_WORDS(RX_PRINT_STAGED_CONTEXTUAL)
#undef RX_PRINT_ACTIVE
#undef RX_PRINT_STAGED
#undef RX_PRINT_CONTEXTUAL
#undef RX_PRINT_STAGED_CONTEXTUAL
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--Keywords") { printKeywords(); return 0; }
    if (argc == 3 && std::string(argv[1]) == "--Tokens") {
        try { return inspectTokens(argv[2]); }
        catch (const std::exception& error) {
            std::cerr << robix::diagnosticText(error.what()) << '\n';
            return 1;
        }
    }
    int first = 1;
    if (argc >= 3 && std::string(argv[1]) == "--Edition") {
        if (std::string(argv[2]) != "1") {
            std::cerr << "Unsupported Robix edition\n";
            return 1;
        }
        first = 3;
    }
    const bool library = first < argc && std::string(argv[first]) == "--Library";
    if (library) ++first;
    const bool bootstrapForeign = first < argc && std::string(argv[first]) == "--TrustBootstrap";
    if (bootstrapForeign) ++first;
    const bool script = first < argc && std::string(argv[first]) == "--Script";
    if (script) ++first;
    const bool freestanding = first < argc && std::string(argv[first]) == "--Freestanding";
    if (freestanding) ++first;
    std::string allocatorMode;
    if (first + 1 < argc && std::string(argv[first]) == "--AllocatorMode") {
        allocatorMode = argv[first + 1];
        if ((allocatorMode != "None" && allocatorMode != "External" && allocatorMode != "System") ||
            (freestanding && allocatorMode == "System")) {
            std::cerr << "invalid allocator policy for the selected runtime\n";
            return 1;
        }
        first += 2;
    }
    const bool memoryReport = first < argc && std::string(argv[first]) == "--MemoryReport";
    if (memoryReport) ++first;
    const bool strictGrowth = first < argc && std::string(argv[first]) == "--StrictGrowth";
    if (strictGrowth) ++first;
    std::string stackLimit;
    if (first + 1 < argc && std::string(argv[first]) == "--StackBudget") {
        stackLimit = argv[first + 1];
        first += 2;
    }
    std::string packageRoot;
    if (first + 1 < argc && std::string(argv[first]) == "--PackageRoot") {
        packageRoot = argv[first + 1];
        first += 2;
    }
    std::string inspect;
    if (first + 1 < argc && std::string(argv[first]) == "--InspectSession") {
        inspect = argv[first + 1];
        first += 2;
    }
    const bool diagnosticRecords = first < argc && std::string(argv[first]) == "--DiagnosticRecords";
    if (diagnosticRecords) ++first;
    const bool runtimeDiagnostics = first < argc && std::string(argv[first]) == "--RuntimeDiagnostics";
    if (runtimeDiagnostics) ++first;
    const bool warnRawExit = first < argc && std::string(argv[first]) == "--WarnRawExit";
    if (warnRawExit) ++first;
    unsigned exitSettings = RobixExitAuto;
    if (first + 1 < argc && std::string(argv[first]) == "--ExitSettings") {
        const std::string value = argv[first + 1];
        if (value.empty() || value.size() > 2 || value.find_first_not_of("0123456789") != std::string::npos) return 1;
        exitSettings = static_cast<unsigned>(std::stoul(value));
        if (exitSettings > 31 || (exitSettings & RobixExitModeMask) == RobixExitModeMask) return 1;
        first += 2;
    }
    std::set<std::string> trusted;
    while (first + 1 < argc && std::string(argv[first]) == "--TrustPackage") {
        const std::string name = argv[first + 1];
        if (!robix::packageName(name) || name.find('.') == std::string::npos) return 1;
        trusted.insert(name);
        first += 2;
    }
    std::filesystem::path subject, dependencyReport;
    std::vector<std::pair<std::string, std::string>> associations;
    if (first + 1 < argc && std::string(argv[first]) == "--TestSubject") {
        subject = std::filesystem::absolute(argv[first + 1]).lexically_normal();
        first += 2;
        while (first + 2 < argc && std::string(argv[first]) == "--TestDeclaration") {
            const std::string kind = argv[first + 1];
            if (kind != "Function" && kind != "Class" && kind != "Method") return 1;
            associations.emplace_back(kind, argv[first + 2]);
            first += 3;
        }
    }
    if (first + 1 < argc && std::string(argv[first]) == "--DependencyReport") {
        dependencyReport = argv[first + 1];
        first += 2;
    }
    if (argc != first + 2) {
        std::cerr << "Usage: Robixc [--Edition 1] [--Library] [--Script] [--Freestanding] [--MemoryReport] [--StrictGrowth] [--StackBudget bytes] source.rx output.ll\n";
        return 1;
    }
    const auto report = [&](const robix::Diagnostic& issue) {
        if (diagnosticRecords) issue.record(std::cerr);
        else issue.print(std::cerr);
    };
    if (diagnosticRecords) {
        rx_name_diagnostic = [](const char* file, size_t line, size_t column, size_t width, int rule, const char* message,
                                const char* expected, const char* actual) {
            robix::Diagnostic issue{robix::Severity::Warning, {},
                std::string(rule < 10 ? "03.0" : "03.") + std::to_string(rule), message, "Naming convention"};
            issue.span = {file, line, column, line, column + width};
            if (expected) {
                issue.expected = expected;
                issue.actual = actual;
                issue.suggestion = "Use '" + issue.expected + "' in this keyword position.";
            }
            issue.record(std::cerr);
        };
    }
    try {
        if (!stackLimit.empty() && stackLimit.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("stack budget must be a positive byte count");
        const uint64_t stackBudget = stackLimit.empty() ? 0 : std::stoull(stackLimit);
        if (!stackLimit.empty() && !stackBudget) throw std::runtime_error("stack budget must be positive");
        const auto path = std::filesystem::absolute(argv[first]).lexically_normal();
        if (path.extension()==".rxu" || path.extension()==".rx3d")
            throw robix::DiagnosticFailure({robix::Severity::Error, argv[first], "Unit004",
                                            "reserved for future development", "Reserved source format"});
        if (path.extension()!=".rx")
            throw robix::DiagnosticFailure({robix::Severity::Error, argv[first], "Unit005",
                                            "source requires .rx or .test.rx", "Unsupported source format"});
        const auto testFile = [](const std::filesystem::path& file) {
            const auto name = file.filename().string();
            return name.size() > 8 && name.compare(name.size() - 8, 8, ".test.rx") == 0;
        };
        if (!subject.empty() && (!testFile(path) || subject.extension() != ".rx" || testFile(subject)))
            throw std::runtime_error("TestSubject requires a .test.rx suite and an ordinary .rx subject");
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
        if (std::filesystem::exists(path) && (!std::filesystem::is_regular_file(path) ||
                                             std::filesystem::file_size(path) > 8 * 1024 * 1024))
            throw std::runtime_error("input requires a regular source file of at most eight MiB");
        std::ifstream input(argv[first], std::ios::binary);
        if (!input) throw std::runtime_error("cannot open source");
        const auto packages = packageRoot.empty() ? (subject.empty() ? path : subject).parent_path() / "Packages" :
                                                    std::filesystem::path(packageRoot);
        const auto toolDirectory = std::filesystem::absolute(argv[0]).parent_path();
        const auto installation = robix::installationRoot(toolDirectory);
        const auto standard = installation.empty() ? toolDirectory / "Packages" : installation / "Packages/Builtin";
        Compiler compiler(input, packages, standard, std::move(trusted), argv[first],
                          diagnosticRecords, runtimeDiagnostics, warnRawExit, exitSettings);
        const auto ir = compiler.compile(library, script, freestanding, stackBudget, memoryReport, strictGrowth,
                                         inspect, subject, associations, allocatorMode, bootstrapForeign);
        std::ofstream output(argv[first + 1]);
        output << ir;
        output.close();
        if (!output) throw std::runtime_error("cannot write LLVM IR");
        if (!dependencyReport.empty()) {
            std::ofstream reportFile(dependencyReport);
            reportFile << '[';
            bool comma = false;
            for (const auto& file : compiler.dependencies()) {
                if (comma) reportFile << ',';
                reportFile << robix::jsonString(file);
                comma = true;
            }
            reportFile << "]\n";
            reportFile.close();
            if (!reportFile) throw std::runtime_error("cannot write dependency report");
        }
    } catch (const robix::DiagnosticFailure& failure) {
        report(failure.detail);
        return 1;
    } catch (const std::filesystem::filesystem_error&) {
        report({robix::Severity::Error, argv[first], "Input001", "unable to access source or output", "File access failed"});
        return 1;
    } catch (const std::runtime_error& error) {
        report({robix::Severity::Error, argv[first], "Input001", error.what(), "Invalid compiler input"});
        return 1;
    } catch (const std::exception&) {
        report({robix::Severity::Fatal, argv[first], "Internal001",
                "the compiler violated an internal invariant", "Internal compiler defect"});
        return 1;
    }
}
