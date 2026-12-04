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
    std::map<std::string, std::set<std::string>> packageDependencies;
    std::map<std::string, std::string> extensionOwners;
    std::string packageScope, activePackage, standalonePackage;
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
        auto& from = liveAllocation(identifier());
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

    struct Field {
        std::string name;
        std::string type;
        bool hidden = false;
        std::string ownership;
        bool padding = false;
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
        bool packed = false;
        bool destructor = false;
        bool constructor = false;
        std::vector<std::string> constructorParameters;
    };
    struct TypeTemplate {
        std::vector<std::string> parameters;
        std::string declaration;
        std::string file;
        std::string scope;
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

    template<class Parse>
    auto expandSyntax(const std::string& canonical, Parse parse) {
        if (++syntaxExpansions > 4096 || syntaxDepth >= 64)
            throw robix::DiagnosticFailure(error("Syntax004", "Package syntax limit", "syntax expansion budget exhausted"));
        struct Expansion {
            size_t& depth;
            explicit Expansion(size_t& active) : depth(active) { ++depth; }
            ~Expansion() { --depth; }
        } expansion(syntaxDepth);
        const auto site = sourceSpan();
        const auto spelling = token;
        if (!packageScope.empty() && extensionOwners.count(spelling))
            checkPackageVisibility(extensionOwners.at(spelling));
        token = canonical;
        try {
            return parse();
        } catch (robix::DiagnosticFailure& failure) {
            failure.detail.related.push_back({"Expanded package syntax " + spelling, site});
            if (syntaxOrigins.count(spelling))
                failure.detail.related.push_back({"Package syntax declared here", syntaxOrigins.at(spelling)});
            throw;
        } catch (const std::runtime_error& error) {
            auto issue = this->error("Syntax002", "Package syntax expansion", error.what());
            issue.related.push_back({"Expanded package syntax " + spelling, site});
            if (syntaxOrigins.count(spelling))
                issue.related.push_back({"Package syntax declared here", syntaxOrigins.at(spelling)});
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
            if (index) expect(",");
            arguments.push_back(type());
            if (arguments.back() == "$T") throw std::runtime_error("generic type needs a concrete argument");
        }
        expect(">");
        std::string instance = name;
        for (const auto& argument : arguments) {
            const auto spelling = argument == "Ptr?" ? "Ptr$0" : argument;
            instance += "$" + (arguments.size() > 1 ? std::to_string(spelling.size()) + "$" : "") + spelling;
        }
        if (classes.count(instance) || interfaces.count(instance)) return instance;
        if (!instantiating.insert(instance).second)
            throw std::runtime_error("recursive generic layout '" + instance + "'");

        auto savedSource = std::move(source);
        auto savedPath = std::move(sourcePath);
        auto savedPackageScope = packageScope;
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
        return instance;
    }

    void rememberTemplate(const std::string& name, size_t start, size_t headerEnd, bool contract) {
        expect("<");
        std::vector<std::string> parameters;
        for (;;) {
            const auto parameter = identifier();
            if (unavailable(parameter) || parameter == name ||
                std::find(parameters.begin(), parameters.end(), parameter) != parameters.end())
                throw std::runtime_error("invalid generic type parameter");
            parameters.push_back(parameter);
            if (token != ",") break;
            advance();
        }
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
                auto parameterText = source.substr(headerEnd, bodyStart-headerEnd);
                for (char& byte : parameterText) if (byte != '\n') byte = ' ';
                typeTemplates.emplace(name, TypeTemplate{parameters,
                    prefix + source.substr(start, headerEnd-start) + parameterText +
                    source.substr(bodyStart,end-bodyStart), sourcePath, packageScope, contract});
            }
        }
    }

    std::string type(bool allowVoid = false, bool allowInterface = false, bool allowOwner = false) {
        auto name = token;
        if (typeBindings.count(name)) {
            advance();
            return typeBindings.at(name);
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
        const auto start = tokenStart, end = position;
        advance();
        name = referenceName(std::move(name));
        if (typeTemplates.count(name)) {
            const auto concrete = specialize(name);
            if (!allowInterface && interfaces.count(concrete))
                throw std::runtime_error("interface types require a parameter position");
            if (!allowOwner) requireCopyableType(concrete);
            return concrete;
        }
        if (!rx_kernel_type(name.c_str()) && !exitCodeType(name) && !classes.count(name) && !enums.count(name) &&
            !(allowInterface && interfaces.count(name))) {
            auto issue = error("Type001", "Unknown type", "unknown type '" + name + "'");
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (!allowOwner) requireCopyableType(name);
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

    static Value floatLiteral(const std::string& type, std::string text, bool negative = false) {
        uint64_t bits;
        if (text == "Infinity" || text == "NaN") {
            bits = text == "Infinity" ? UINT64_C(0x7ff0000000000000) : UINT64_C(0x7ff8000000000000);
            if (negative) bits |= UINT64_C(0x8000000000000000);
        } else {
            text = numericText(std::move(text));
            if (negative) text.insert(text.begin(), '-');
            const auto number = type == "Float32" ? parseFloat<float>(text, type) : parseFloat<double>(text, type);
            std::memcpy(&bits, &number, sizeof bits);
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
        const auto code = emit("insertvalue %callable zeroinitializer, ptr " + target + ", 0");
        return {"$Unary", emit("insertvalue %callable " + code + ", i32 " + capture + ", 1")};
    }

    std::string aggregate(const std::string& name, const Class& cls) {
        const auto layout = irType(name);
        std::vector<Value> initializers;
        bool needsComma = false;
        for (const auto& field : cls.fields) {
            if (field.padding) { initializers.push_back({field.type, "zeroinitializer"}); continue; }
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

    Value primary(bool statement = false, const std::string& numericContext = {}) {
        const auto extension = expressionSyntax.find(token);
        if (extension != expressionSyntax.end())
            return expandSyntax(extension->second, [&] { return primary(statement, numericContext); });

        const auto start = tokenStart, end = position;
        auto spelling = token;
        advance();
        if (readingTestSubject && spelling == "Main" && !locals.count(spelling)) spelling = "SubjectMain";
        if (!locals.count(spelling)) spelling = referenceName(std::move(spelling));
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
        if (typeTemplates.count(spelling)) spelling = specialize(spelling);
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
                checkAccess(name, found->hidden);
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
            trapUnless(absent, "nullable");
            return {"Ptr", pointer.operand};
        }
        if (spelling == "String") {
            expect("(");
            if (!stringSpelling(token))
                throw std::runtime_error("String requires a literal");
            auto text = primary();
            expect(")");
            text.type = "String";
            return text;
        }
        if (!spelling.empty() && spelling.front() == 39) {
            const auto bytes = decodedLiteral(spelling);
            uint32_t scalar = 0;
            rx_scalar(bytes.data(), bytes.size(), &scalar);
            return {"Char", std::to_string(scalar)};
        }
        if (integerWidth(spelling) || spelling == "Float32" || spelling == "Float64") {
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
            auto result = value(numericContext);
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
                    auto slot = reserveEntry(irType(concrete));
                    instructions += "  store " + irType(concrete) + " " + arg.operand + ", ptr " + slot + "\n";
                    arg.operand = slot;
                }
                args += irType(formal) + " " + arg.operand;
            }
            expect(")");
            if (external.count(spelling)) directForeignCalls.insert(spelling);
            if (!signature.thrown.empty()) {
                if (signature.result == "Void" && !statement)
                    throw std::runtime_error("Void call requires statement position");
                return checkedCall(spelling, signature, args,
                    robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            }
            const auto call = "call " + (callingConventions.count(spelling) ? callingConventions.at(spelling) : "") + irType(signature.result) + " @" + symbol(spelling) + "(" + args + ")";
            if (signature.result == "Void") {
                if (!statement) throw std::runtime_error("Void call requires statement position");
                instructions += "  " + call + "\n";
                return {"Void", ""};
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
        if (found == locals.end()) {
            auto issue = error("Source001", "Unknown value", "unknown value '" + spelling + "'");
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            throw robix::DiagnosticFailure(std::move(issue));
        }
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
            return loadValue(found->second.type, mutableSlots.at(spelling));
        return found->second;
    }

    std::string thunkName(const std::string& concrete, const std::string& method) {
        return "@interface." + concrete + "." + method;
    }

    Value interfaceArgument(const std::string& contract) {
        auto receiver = concreteValue(value(), contract);
        if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before borrowing it");
        if (receiver.type == contract) return receiver;
        const auto cls = classes.find(receiver.type);
        if (cls == classes.end() || !cls->second.contracts.count(contract))
            throw std::runtime_error("expected implementation of " + contract + ", found " + receiver.type);
        const auto concrete = irType(receiver.type);
        const auto slot = reserveEntry(concrete);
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
                if (field.padding) continue;
                const auto a = emit("extractvalue " + layout + " " + left.operand + tail);
                const auto b = emit("extractvalue " + layout + " " + right.operand + tail);
                equal = emit("and i1 " + equal + ", " + equalValues({field.type, a}, {field.type, b}).operand);
            }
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

    Value member(const std::string& numericContext = {}) {
        auto receiver = primary(false, numericContext);
        while (token == "." || (token == "(" &&
               (classes.count(receiver.type) || (isLet(receiver) && classes.count(receiver.currentType))))) {
            receiver = concreteValue(receiver, {}, false, true);
            if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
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
                    if (field.padding || field.name != name) continue;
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

    Value value(const std::string& numericContext = {}) {
        auto lhs = member(numericContext);
        // Infix operations evaluate left to right, with parentheses for grouping.
        static const std::map<std::string, std::string> operations = {
            {"^", "xor"}, {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"&", "and"}, {"|", "or"}, {"==", "eq"}, {"!=", "ne"}
        };
        while (operations.count(token) || infixFunctions.count(token)) {
            const auto op = token;
            const auto operatorSite = infixFunctions.count(op) ? sourceSpan() : robix::SourceSpan{};
            auto rhs = infixFunctions.count(op) ?
                expandSyntax(op, [&] { advance(); return member(numericContext); }) :
                [&] { advance(); return member(numericContext); }();
            lhs.narrowedBinding.clear();
            lhs.narrowedType.clear();
            if (op == "+" && lhs.type == rhs.type && (lhs.type == "Ptr" || lhs.type == "String")) {
                const auto left = literalBytes.find(lhs.operand), right = literalBytes.find(rhs.operand);
                if (left == literalBytes.end() || right == literalBytes.end())
                    throw std::runtime_error("string concatenation requires compile-time string literals");
                lhs = stringConstant(left->second + right->second, lhs.type);
                continue;
            }
            if (!operations.count(op)) {
                const auto& sig = functions.at(op);
                lhs = concreteValue(lhs, sig.parameters[0]);
                rhs = concreteValue(rhs, sig.parameters[1]);
                if (lhs.type != sig.parameters[0] || rhs.type != sig.parameters[1]) {
                    auto issue = error("Type002", "Operator type mismatch", "operand type mismatch for " + op);
                    issue.expected = sig.parameters[0] + ", " + sig.parameters[1];
                    issue.actual = lhs.type + ", " + rhs.type;
                    issue.span = operatorSite;
                    if (syntaxOrigins.count(op))
                        issue.related.push_back({"Package operator declared here", syntaxOrigins.at(op)});
                    throw robix::DiagnosticFailure(std::move(issue));
                }
                lhs = {sig.result, emit("call " + irType(sig.result) + " @" + symbol(op) + "(" +
                                        irType(lhs.type) + " " + lhs.operand + ", " +
                                        irType(rhs.type) + " " + rhs.operand + ")")};
                continue;
            }
            lhs = concreteValue(lhs, isLet(rhs) ? rhs.currentType : rhs.type);
            rhs = concreteValue(rhs, lhs.type);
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
                if (lhs.operand.find_first_not_of("-0123456789") == std::string::npos &&
                    rhs.operand.find_first_not_of("-0123456789") == std::string::npos) {
                    lhs = constantIntegerArithmetic(op, lhs, rhs);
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
        const auto start = tokenStart, end = position;
        const auto spelling = token;
        auto result = concreteValue(value(required), required);
        if (result.freshOwner) throw std::runtime_error("destructible objects require an inferred local owner");
        if (result.type != required) {
            auto issue = error("Type001", "Type mismatch", "expected " + required + ", found " + result.type);
            issue.expected = required;
            issue.actual = result.type;
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            if (expressionSyntax.count(spelling) && syntaxOrigins.count(spelling))
                issue.related.push_back({"Package syntax " + spelling + " declared here", syntaxOrigins.at(spelling)});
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
               constants.count(name) || typeTemplates.count(name);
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

    void checkPackageVisibility(const std::string& owner) const {
        const auto caller = owningPackage(packageScope);
        if (caller.empty() || caller == owner) return;
        const auto direct = packageDependencies.find(caller);
        if (owner.empty() || direct == packageDependencies.end() || !direct->second.count(owner))
            throw std::runtime_error("managed package must import its qualified dependencies explicitly");
    }

    std::string referenceName(std::string name) {
        for (auto scope = packageScope; !scope.empty();) {
            const auto candidate = scope + "." + name;
            if (declaredPackageName(candidate) || (token == "." && packagePrefixes.count(candidate))) {
                name = candidate;
                break;
            }
            const auto dot = scope.rfind('.');
            if (dot == std::string::npos) break;
            scope.resize(dot);
        }
        while (token == "." && packagePrefixes.count(name)) {
            advance();
            name += "." + identifier();
        }
        if (!packageScope.empty() && declaredPackageName(name)) checkPackageVisibility(owningPackage(name));
        if (coreImported && name == "Robix.Core.ExitCode") {
            checkPackageVisibility("Robix.Core");
            return "ExitCode";
        }
        if (coreImported && name == "ExitCode") checkPackageVisibility("Robix.Core");
        return name;
    }

    bool voidCallAtCursor() {
        if (token.empty() || !rx_letter(token.front()) || locals.count(token)) return false;
        if (packageScope.empty() && !packagePrefixes.count(token))
            return functions.count(token) && functions.at(token).result == "Void";
        const auto first = token;
        const auto start = tokenStart, end = position;
        advance();
        const auto name = referenceName(first);
        token = first;
        tokenStart = start;
        position = end;
        return functions.count(name) && functions.at(name).result == "Void";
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

    void bindMemberFields(const std::string& name, const Class& cls, size_t inheritedFields,
                          bool destructor) {
        for (size_t index = 0; index < cls.fields.size(); ++index) {
            const auto& field = cls.fields[index];
            if (field.padding || (field.hidden && index < inheritedFields)) continue;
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
            bindMemberFields(name, cls, inheritedFields, true);
        }
        expect(")"); expect("{");
        memberOwner = name;
        beginTrace(name + (constructor ? ".Constructor" : ".Destructor"), site);
        // Constructor initialization publishes one complete aggregate.
        // Destructors use the ordinary Void statement and return verifier.
        if (constructor) {
            expect("Return");
            expect("Fields"); expect("(");
            const auto result = aggregate(name, cls);
            expect(")"); expect(";");
            for (const auto& field : allocations) unregisterCleanup(field);
            endTrace();
            instructions += "  ret " + irType(name) + " " + result + "\n";
        } else {
            statements("Void");
            if (!terminateWithError()) returnStatement("Void");
        }
        expect("}");
        traceFrame.clear();
        allocations.clear();
        const auto body = "define internal " + (constructor ? irType(name) : "void") + " @" +
                          name + (constructor ? ".$constructor(" : ".$destructor(") + arguments +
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
        cls.abstract = abstract;
        cls.sealed = sealed;
        cls.structure = structure;
        cls.packed = packed;
        if (token == ":") {
            advance();
            auto readParent = [&] {
                auto parent = referenceName(identifier());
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
                std::string ownership;
                if (token == "Owned" || token == "Manual") {
                    if (structure || abstract || !hidden)
                        throw std::runtime_error("resource fields require a private concrete class field");
                    ownership = token;
                    advance();
                    expect("Int32");
                }
                const auto fieldType = ownership.empty() ? type() : "Ptr";
                expect(";");
                cls.fields.push_back({field, fieldType, hidden, ownership});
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
            const auto methodSite = runtimeDiagnostics ? sourceSpan() : robix::SourceSpan{};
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
            beginTrace(name + "." + method, methodSite);
            if (!shared) bindMemberFields(name, cls, inheritedFieldCount, false);
            statements(result);
            if (!terminateWithError()) returnStatement(result);
            expect("}");
            traceFrame.clear();
            allocations.clear();
            bodies += "define " + packageLinkage() + irType(result) + " @" + name + "." + method + "(" +
                      (shared ? "" : irType(name) + " %self") + ") {\n" + entryStorage + instructions.lower() + "}\n";
            memberOwner.clear();
            instructions.clear();
            entryStorage.clear();
            locals.clear();
            mutableSlots.clear();
        }
        expect("}");
        if (std::any_of(cls.fields.begin(), cls.fields.end(), [](const Field& field) {
                return !field.ownership.empty();
            }) && (!cls.constructor || !cls.destructor))
            throw std::runtime_error("resource fields require Constructor and Destructor");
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
                               "(ptr %context) {\n" + entryStorage + instructions.lower() + "  ret " + irType(result) +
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
        if (name == "Main" && (!functions.count(name) || !exitCodeType(functions.at(name).result))) return "main";
        if (name.find('.') != std::string::npos) return name;
        return "Robix." + name;
    }

    bool unavailable(const std::string& name) const {
        return interruptHandlers.count(name) || dmaContracts.count(name) || allocators.count(name) || statementSyntax.count(name) || expressionSyntax.count(name) ||
               declarationSyntax.count(name) || exitCodeType(name) || exitCatalogs.count(name) || rx_kernel_primitive(name.c_str()) || rx_reserved_word(name.c_str()) || typeTemplates.count(name) || enums.count(name) || interfaces.count(name) || classes.count(name) || functions.count(name) ||
               constants.count(name) || packagePrefixes.count(name) || packageAttributes.count(name);
    }

    void functionDeclaration(bool package, bool infix = false, bool foreign = false, bool overload = false, bool unsafeForeign = false) {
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
        if (package && leaf == "Main") throw std::runtime_error("packages cannot declare the application entry point");
        const bool subjectMain = readingTestSubject && leaf == "Main";
        const auto declaredName = subjectMain ? std::string("SubjectMain") : infix ? leaf : declarationName(leaf);
        auto name = declaredName;
        if (overload) {
            if (declaredName == "Main" || !functions.count(declaredName) || external.count(declaredName) ||
                genericFunctions.count(declaredName) || constantGenerics.count(declaredName) ||
                infixFunctions.count(declaredName) || functions.at(declaredName).result == "Void" ||
                !functions.at(declaredName).thrown.empty())
                throw std::runtime_error("Overload requires an existing concrete value-returning function");
            auto& group = overloads[declaredName];
            if (group.empty()) group.push_back(declaredName);
            name += "$" + std::to_string(group.size());
            if (token == "<") throw std::runtime_error("generic overload declarations are unsupported");
        }
        activeFunction = name;
        if (foreign && name.rfind("mem_", 0) == 0)
            throw std::runtime_error("reserved internal memory-service symbol");
        if (unavailable(name) || (package && name == "Main"))
            throw std::runtime_error("unavailable function name '" + name + "'");
        std::string constantParameter;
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
        if (infix) {
            registerInfix(name, sig);
            syntaxOrigins.emplace(name, declarationSite);
            extensionOwners.emplace(name, activePackage);
            if (!activePackage.empty()) verifyExtensionFunction(name, sig);
        }
        if (overload) {
            if (sig.result == "Void") throw std::runtime_error("overloads must return a value");
            auto& group = overloads.at(declaredName);
            for (const auto& candidate : group)
                if (functions.at(candidate).parameters == sig.parameters)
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
        expect("{");
        functionThrows = sig.thrown;
        beginTrace(declaredName, declarationSite);
        statements(sig.result);
        if (!terminateWithError()) returnStatement(sig.result);
        expect("}");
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

    void statements(const std::string& resultType) {
        while (token == "Var" || token == "Mut" || token == "Let" || token == "Async" || token == "Await" ||
               token == "Asm" || token == "Release" || token == "DropShared" || token == "WriteCell" ||
               token == "WriteRef" || token == "BufferWrite" || token == "ScopeBudget" || voidCallAtCursor() ||
               mutableSlots.count(token) || allocation(token) || token == "Unsafe" || token == "If" || token == "While" || token == "Try" || token == "Report" ||
               statementSyntax.count(token))
            statement(resultType);
    }

    bool exceptionType(const std::string& name) const {
        const auto found = classes.find(name);
        return enums.count(name) || (found != classes.end() && found->second.structure);
    }

    void returnStatement(const std::string& resultType) {
        if (scriptEntry && warnRawExit && !freestanding && !scriptExitWarned) {
            warnIntegerExit(sourceSpan());
            scriptExitWarned = true;
        }
        expect("Return");
        Value returned{resultType, {}};
        if (resultType != "Void") returned = typedValue(resultType);
        expect(";");
        cleanup();
        endTrace();
        if (functionThrows.empty()) {
            instructions += "  ret " + irType(resultType) + (resultType == "Void" ? "" : " " + returned.operand) + "\n";
        } else {
            if (resultType != "Void") storeValue(returned, "%exception.result");
            instructions += "  ret i1 false\n";
        }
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
            if (dispatchException(errorValue)) return true;
        } else expect(";");
        runtimeFailure(panic ? "Panic" : "UnhandledException", site);
        declareCleanupRuntime();
        instructions.append(robix::ir::Unwind{});
        abortExecution(6);
        return true;
    }

    void finishErrorBlock(const std::string& resultType, const std::string& next, size_t depth) {
        statements(resultType);
        if (!terminateWithError()) {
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

    void statement(const std::string& resultType) {
        if (token == "Try") return tryStatement(resultType);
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
            return;
        }
        if (token == "ScopeBudget") {
            advance();
            expect("(");
            const auto budget = positiveBudget();
            expect(")"); expect("{");
            auto savedLocals = locals;
            const auto savedSlots = mutableSlots;
            const auto priorScope = allocationScope;
            allocationScope = allocations.size();
            entryStorage += "  ; robix.scope.budget " + std::to_string(budget) + "\n";
            statements(resultType);
            entryStorage += "  ; robix.scope.end\n";
            const bool terminated = terminateWithError();
            expect("}");
            if (terminated)
                instructions += "afterBudget" + std::to_string(nextRegister++) + ":\n";
            else cleanup(allocationScope);
            allocations.resize(allocationScope);
            allocationScope = priorScope;
            if (!terminated) mergeLetTypes(savedLocals, false);
            locals = savedLocals;
            mutableSlots = savedSlots;
            return;
        }
        if (token == "Asm") throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        if (token == "Async" || token == "Await")
            throw std::runtime_error(token + " syntax requires its execution feature");
        const auto extension = statementSyntax.find(token);
        if (extension != statementSyntax.end())
            return expandSyntax(extension->second, [&] { statement(resultType); });
        if (token == "If" || token == "While") {
            const bool loop = token == "While";
            if (loop) forgetLetTypes(locals);
            advance();
            const auto id = std::to_string(nextRegister++);
            auto test = "test" + id, body = "body" + id, end = "end" + id;
            instructions += "  br label %" + test + "\n" + test + ":\n";
            expect("(");
            const auto predicate = typedValue("Bool");
            expect(")"); expect("{");
            instructions += "  br i1 " + predicate.operand + ", label %" + body + ", label %" + end + "\n" + body + ":\n";
            auto outer = locals;
            if (!predicate.narrowedBinding.empty()) {
                for (auto& [name, local] : locals)
                    if (isLet(local) && local.operand == predicate.narrowedBinding) local.currentType = predicate.narrowedType;
            }
            auto outerSlots = mutableSlots;
            const auto outerScope = allocationScope;
            allocationScope = allocations.size();
            if (loop) instructions += "  ; robix.loop.begin\n";
            statements(resultType);
            if (loop) instructions += "  ; robix.loop.end\n";
            bool terminated = terminateWithError();
            if (terminated) {
                // The error edge already unwinds the allocations it leaves behind.
            } else if (token == "Return") {
                returnStatement(resultType);
                terminated = true;
            } else {
                cleanup(allocationScope);
                instructions += "  br label %" + (loop ? test : end) + "\n";
            }
            allocations.resize(allocationScope);
            allocationScope = outerScope;
            expect("}");
            if (!terminated && !loop) mergeLetTypes(outer, true);
            locals = std::move(outer);
            mutableSlots = std::move(outerSlots);
            instructions += end + ":\n";
            return;
        }
        if (token == "BufferWrite") {
            advance();
            expect("(");
            const auto address = bufferElement();
            expect(",");
            const auto data = typedValue("Int32");
            expect(")"); expect(";");
            storeValue(data, address);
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
                            ", ptr " + found->second.operand + ", align 1\n";
            return;
        }
        if (token == "DropShared") {
            advance();
            expect("(");
            auto& item = handle(identifier(), "shared");
            requireCurrentScope(item);
            expect(")"); expect(";");
            releaseAllocation(item);
            item.address.clear();
            return;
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
            return;
        }
        if (token == "Unsafe") {
            if (!loading.empty() || !packageScope.empty()) throw std::runtime_error("managed packages cannot use raw Unsafe operations");
            advance();
            expect("(");
            if (token == "Asm") {
                inlineAssembly(true);
                expect(")"); expect(";");
                return;
            }
            if (external.count(token)) {
                if (foreignCall(true).type != "Void")
                    throw std::runtime_error("Unsafe statement requires a Void call");
                expect(")"); expect(";");
                return;
            }
            static const std::set<std::string> operations = {"Store", "DeviceStore", "AtomicStore", "MemoryBarrier", "SimdAdd4"};
            if (!operations.count(token)) throw std::runtime_error("expected a supported Unsafe statement");
            const auto operation = token;
            rawStatement(operation);
            expect(")"); expect(";");
            return;
        }
        if (voidCallAtCursor()) {
            if (primary(true).type != "Void") throw std::runtime_error("expected a Void call");
            expect(";");
            return;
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
            return;
        }
        if (locals.count(token) && isLet(locals.at(token))) {
            const auto name = identifier();
            expect("=");
            const auto replacement = value();
            expect(";");
            assignLet(locals.at(name), replacement, false);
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
        if (allocation(token))
            throw std::runtime_error("cannot reassign ownership binding '" + token + "'");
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
            const auto origin = sourceSpan();
            initializeAllocation(name);
            auto* item = allocation(name);
            if (item && item->ownershipTrace.empty()) item->origin = origin;
            expect(";");
            return;
        }
        const bool newBorrow = token == "MutRef" || token == "MutBorrowCell";
        auto initial = declared.empty() ? concreteValue(value()) : typedValue(declared);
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
            const auto slot = reserveEntry(irType(initial.type));
            instructions += "  store " + irType(initial.type) + " " + initial.operand +
                            ", ptr " + slot + "\n";
            mutableSlots.emplace(name, slot);
        }
    }

    uint64_t positiveBudget() {
        if (token.empty() || token.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("memory budget requires a positive byte count");
        const auto budget = std::stoull(token);
        advance();
        if (!budget) throw std::runtime_error("memory budget requires a positive byte count");
        return budget;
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
        expect("Package");
        const auto declared = dottedName();
        if ((!name.empty() && declared != name) || declared.find('.') == std::string::npos || !robix::packageName(declared))
            throw robix::DiagnosticFailure(error("Package003", "Package identity mismatch",
                                                "expected package " + name + ", found " + declared));
        expect("Version");
        const auto version = packageString("version");
        expect("Edition");
        const auto edition = packageString("edition");
        expect(";");
        robix::PackageVersion parsed;
        if (edition != "1" || !robix::PackageVersion::parse(version, parsed))
            throw robix::DiagnosticFailure(error("Package004", "Unsupported package metadata",
                                                "packages require a canonical major.minor.patch version and Edition 1"));
        if (!robix::PackageVersion::satisfies(version, requested))
            throw robix::DiagnosticFailure(error("Package004", "Incompatible package version",
                                                name + " " + version + " does not satisfy " + requested));
        if (packageBlocks.count(declared)) throw std::runtime_error("package identity conflicts with " + declared);
        packageVersions.emplace(declared, version);
        registerPackagePrefix(declared);
        activePackage = packageScope = declared;
        namespacedImports = true;
    }

    void importPackage() {
        const auto site = sourceSpan();
        advance();
        const auto name = dottedName();
        std::string requested;
        if (token == "Version") { advance(); requested = packageString("version requirement"); }
        expect(";");
        const bool qualified = name.find('.') != std::string::npos;
        if (!activePackage.empty()) {
            if (!qualified) throw std::runtime_error("managed packages must use qualified dependency names");
            packageDependencies[activePackage].insert(name);
        }
        if (!requested.empty() && !qualified) throw std::runtime_error("versioned imports require a qualified package name");
        if (loaded.count(name)) {
            if (!requested.empty() && !robix::PackageVersion::satisfies(packageVersions.at(name), requested)) {
                auto issue = error("Package004", "Incompatible package version", name + " does not satisfy " + requested);
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            return;
        }
        if (loading.size() >= 32 || loaded.size() + loading.size() >= 128)
            throw std::runtime_error("package import budget exceeds 32 nested or 128 total imports");
        if (!loading.insert(name).second) throw std::runtime_error("cyclic import: " + name);
        const auto found = robix::findPackage(name.rfind("Robix.", 0) == 0 ? standardPackages : packageRoot, name);
        if (found.location.empty() && name == "Robix.Core") {
            if (!robix::PackageVersion::satisfies("1.0.0", requested))
                throw std::runtime_error("Robix.Core 1.0.0 does not satisfy " + requested);
            importCore();
            packageVersions.emplace(name, "1.0.0");
            registerPackagePrefix(name);
            loading.erase(name);
            loaded.insert(name);
            return;
        }
        if (!found.caseMatch.empty())
            report({robix::Severity::Warning, {}, "03.18", "import '" + name + "' differs in case from " + found.caseMatch,
                    "Import spelling", found.caseMatch, name, "Use the exact package filename.", site});
        if (found.location.empty()) {
            auto issue = error("Package005", "Package not found", "cannot open package " + name + " with that exact spelling");
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (std::filesystem::file_size(found.location) > 1024 * 1024)
            throw std::runtime_error("package source exceeds one MiB: " + name);
        std::ifstream file(found.location, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open package " + name);
        verifiedSources.insert(found.location.generic_string());
        auto savedSource = std::move(source);
        auto savedToken = token;
        const auto savedPosition = position, savedStart = tokenStart;
        auto savedPath = std::move(sourcePath);
        auto savedScope = std::move(packageScope);
        auto savedPackage = std::move(activePackage);
        const bool savedModule = inPackageModule;
        packageScope.clear();
        activePackage.clear();
        inPackageModule = false;
        sourcePath = found.location.string();
        source.resize(1024 * 1024 + 1);
        file.read(source.data(), static_cast<std::streamsize>(source.size()));
        source.resize(static_cast<size_t>(file.gcount()));
        if (file.bad() || source.size() > 1024 * 1024) throw std::runtime_error("cannot read bounded package source: " + name);
        importedBytes += source.size();
        if (importedBytes > 8 * 1024 * 1024) throw std::runtime_error("package input budget exceeds eight MiB");
        prepareSource();
        if (qualified) packageHeader(name, requested);
        if (name == "Robix.Core") importCore();
        declarations(true);
        source = std::move(savedSource);
        token = std::move(savedToken);
        position = savedPosition;
        tokenStart = savedStart;
        sourcePath = std::move(savedPath);
        packageScope = std::move(savedScope);
        activePackage = std::move(savedPackage);
        inPackageModule = savedModule;
        loading.erase(name);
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
        const auto name = identifier();
        if (unavailable(name) || name == "SuppressSafety" || name == "Unchecked" || name == "ExternalName")
            throw std::runtime_error("unavailable package attribute " + name);
        expect("=");
        const auto validator = activePackage + "." + identifier();
        expect(";");
        if (!packageValidators.count(validator)) throw std::runtime_error("unknown package validator " + validator);
        packageAttributes.emplace(name, packageValidators.at(validator));
        extensionOwners.emplace(name, activePackage);
    }

    void declaration(bool package) {
        const auto extension = declarationSyntax.find(token);
        if (extension != declarationSyntax.end())
            return expandSyntax(extension->second, [&] { declaration(package); });
        if (token == "Type")
            throw robix::DiagnosticFailure(error("Keyword001", "Staged keyword", "Type alias declarations require the type-system specification"));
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
            if (packageAttributes.count(attribute)) {
                checkPackageVisibility(extensionOwners.at(attribute));
                if (token != "Function" && token != "[")
                    throw std::runtime_error("package attribute requires a Robix function");
                appliedAttributes.push_back(attribute);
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
            auto name = identifier();
            if (unavailable(name) || name == "Syntax" ||
                name == "Infix" || name == "Extern" || name == "Mut")
                throw std::runtime_error("conflicting syntax name '" + name + "'");
            expect("=");
            auto target = token;
            advance();
            target = referenceName(std::move(target));
            expect(";");
            if (target == "If" || target == "While" || target == "Mut" || target == "Var")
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
            extensionOwners.emplace(name, activePackage);
        }
        else if (package && token == "Infix") {
            requireExtensionContract();
            advance();
            functionDeclaration(true, true);
        }
        else if (token == "Const") {
            advance();
            auto name = declarationName(identifier());
            if (unavailable(name)) throw std::runtime_error("duplicate or reserved constant '" + name + "'");
            expect("=");
            auto initial = value();
            if (!instructions.empty() || (!integerWidth(initial.type) && initial.type != "Bool" &&
                                          initial.type != "Float32" && initial.type != "Float64"))
                throw std::runtime_error("expected a compile-time scalar expression");
            expect(";");
            constants.emplace(name, initial);
        } else if (token == "Import") {
            importPackage();
        } else if (script && !package &&
                   (token == "Var" || token == "Mut" || token == "Let" || token == "Return" || token == "If" ||
                    token == "While" || token == "Unsafe" || token == "Try" || token == "Throw" ||
                    token == "Panic" || token == "Report" || statementSyntax.count(token))) {
            if (functions.count("Main")) throw std::runtime_error("script statements conflict with Main");
            scriptEntry = true;
            beginTrace("Main", runtimeDiagnostics ? sourceSpan() : robix::SourceSpan{});
            statements("Int32");
            if (!terminateWithError()) {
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
            if (activePackage == "Robix.Core") importCore();
            declarations(true);
        } else declarations(false);
        if (!library && !functions.count("Main")) throw std::runtime_error("missing Main function");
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
            throw std::runtime_error("reserved for future development");
        if (path.extension()!=".rx") throw std::runtime_error("source requires .rx or .test.rx");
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
