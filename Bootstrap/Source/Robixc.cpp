#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <sstream>
#include "Naming.h"
#include "Seed.h"
#include "CompilerDebugInfo.h"
#include "NativeSymbols.h"
#include "NativeRuntime.h"
#include "NativeLibraryPaths.h"
#include "RawExitWarning.h"
#include "Kernel.h"
#include "Diagnostic.h"
#include "Lexer.h"
#include "ToolchainLayout.h"
#include "CoreExitCodes.h"
#include "Package.h"
#include "LanguageSyntax.h"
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
#include <memory>
#include <optional>
#include <cmath>
#include <vector>
#include <map>
#include <stdexcept>
#include <string>

struct PointerOrigin {
    std::string owner;
    std::string base;
    uint64_t extent;
    std::string offset = "0";
};

struct Value {
    std::string type;
    std::string operand;
    std::string borrowedFrom;
    bool freshOwner = false;
    std::string currentType;
    std::string narrowedBinding, narrowedType;
    std::string referencePlace;
    size_t borrowOrigin = 0;
    size_t lastBorrowUse = SIZE_MAX;
    bool baseDispatch = false;
    std::optional<PointerOrigin> pointerOrigin;
};

class Compiler {
    std::string source;
    std::map<std::string, std::string> literalBytes;
    std::filesystem::path packageRoot;
    std::filesystem::path standardPackages;
    std::set<std::string> loaded, loading;
    size_t tokensRead = 0, syntaxExpansions = 0, syntaxDepth = 0, importedBytes = 0;
    std::vector<robix::Diagnostic> recoveredSyntax;
    size_t localUseLookahead = 0;
    std::set<std::string> threadSafeExternals;
    std::set<std::string> foreignContracts;
    std::set<std::string> borrowedExternals, scopedCallbackExternals;
    std::set<std::string> nativeLibraries;
    std::vector<std::string> nativeLibraryOrder;
    std::vector<std::filesystem::path> nativeLibraryDirectories;
    bool compilingLibrary = false;
    std::string libraryInit, libraryShutdown;
    enum HostedService : unsigned { StandardInput = RobixHostedInput, StandardOutput = RobixHostedOutput, Environment = 4 };
    unsigned hostedServices = 0;
    struct HostedInitializer {
        std::string function;
        std::string layout;
        std::string destructor;
    };
    struct HostedUnit {
        std::vector<std::string> dependencies;
        std::vector<HostedInitializer> globals;
        std::vector<std::string> constructors;
        std::vector<std::string> shutdown;
    };
    std::map<std::string, HostedUnit> hostedUnits;
    std::map<std::string, std::string> hostedGlobals;
    uint64_t startupBytes = 0;
    size_t startupCalls = 0;
    std::map<std::string, std::string> externalSymbols;
    std::map<std::string, std::string> managedSymbols;
    std::set<std::string> nativeClaims;
    std::map<std::string, std::string> nativeOwnershipSinks;
    std::set<std::string> nativeCallbackAdapters;
    std::set<std::string> defaultCallbackAdapters, scopedCallbackAdapters;
    static bool nativeConvention(const std::string& word) {
        return word == "Cdecl" || word == "Win64" || word == "SysV64";
    }
    bool trustedBootstrap = false;
    std::set<std::string> verifiedSources;
    bool readingTestSubject = false;
    bool readingSourceFile = false;
    std::set<std::string> packagePrefixes, packageBlocks;
    std::set<std::string> trustedPackages;
    std::map<std::string, std::string> packageVersions;
    struct ImportScope {
        enum class Profile { Compatibility, Kernel, Standard };
        std::set<std::string> packages, qualified, wildcards;
        std::set<std::string> languageSyntax;
        std::map<std::string, std::string> aliases, syntax;
        std::map<std::string, std::set<std::string>> selected;
        Profile profile = Profile::Compatibility;
    };
    std::map<std::string, ImportScope> imports;
    std::set<std::string> privateNames;
    std::vector<std::string> importStack;
    std::map<std::string, std::string> extensionOwners;
    std::string packageScope, activePackage, standalonePackage, legacyPackage;
    std::string abiTarget;
    bool arm64AbiTarget() const { return !abiTarget.empty() && abiTarget != "BareMetalX64"; }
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
    struct AttributeClass {
        std::set<std::string> targets;
        std::vector<std::pair<std::string, std::string>> fields;
        Validator validation;
        std::string transform;
        std::string intrinsic;
    };
    std::map<std::string, AttributeClass> attributeClasses;
    std::vector<std::string> attributeMetadata;
    struct AppliedAttribute {
        std::string name;
        std::vector<Value> arguments;
    };
    std::vector<AppliedAttribute> appliedAttributes;
    struct Signature {
        std::vector<std::string> parameters;
        std::string result;
        std::string thrown;
        std::vector<std::string> names;
        std::vector<Value> defaults;
        bool variadic = false;
        bool nativeVariadic = false;
    };
    std::map<std::string, Signature> functions;
    std::string classEntry, classEntryResult;
    struct TestFunction {
        std::string name;
        std::vector<std::string> invocations;
    };
    std::vector<TestFunction> testFunctions;
    std::set<std::string> testNames;
    bool testSection = false;
    bool checkingExceptionAssertion = false;
    bool entryArgumentsLayout = false, classEntryTakesArguments = false;
    struct Generator { Signature signature; size_t count; std::string cleanupLayout; };
    std::map<std::string, Generator> generators;
    std::set<std::string> forwardFunctions;
    std::map<std::string, std::vector<std::string>> overloads;
    std::map<std::string, Value> constants;
    static constexpr uint64_t maximumConstantSteps = 50000;
    static constexpr uint64_t maximumConstantBytes = 1024 * 1024;
    struct ConstantFunction {
        std::vector<std::string> parameters;
        std::string expression, file, scope, package, legacy;
        size_t line = 0, column = 0;
        uint64_t steps = maximumConstantSteps, bytes = maximumConstantBytes;
    };
    std::map<std::string, ConstantFunction> constantFunctions;
    std::set<std::string> compileTimeOnlyFunctions;
    bool constantContext = false, constantBody = false, contractPredicate = false;
    struct Postcondition {
        std::string owner, helper, arguments;
    };
    Postcondition functionPostcondition;
    size_t constantDepth = 0;
    struct EvaluationBudget {
        std::string name;
        uint64_t stepsLeft, bytesLeft;
    };
    std::vector<EvaluationBudget> evaluationBudgets;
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
    robix::CompilerDebugInfo debugInfo;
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
    std::string terminationHandler, panicHandler, memoryFailureHandler;
    bool terminationUsed = false, exitLayoutDeclared = false;
    std::string traceFrame;
    std::string functionThrows;
    struct CatchTarget {
        std::string type, slot, label;
        size_t allocationCount;
    };
    std::vector<CatchTarget> catchTargets;
    Value caughtException;
    struct LoopTarget {
        std::string next, end;
        size_t allocationDepth;
        size_t sourceStart;
        bool breaks = false, continues = false;
    };
    std::vector<LoopTarget> loopTargets;
    std::map<std::string, robix::SourceSpan> syntaxOrigins;
    std::map<std::string, robix::Diagnostic> packageDiagnostics;
    std::map<std::string, std::string> statementSyntax;
    std::map<std::string, std::string> expressionSyntax;
    std::map<std::string, std::string> declarationSyntax;
    std::map<std::string, std::string> typeSyntax;
    std::map<std::string, std::string> modifierSyntax, memberSyntax;
    std::map<std::string, std::string> patternSyntax;
    std::map<std::string, std::string> operatorSyntax;
    std::map<std::string, Value> literalSyntax;
    struct GrammarElement {
        enum class Quantifier { Once, Optional, Repeat };
        std::string literal, capture, type;
        std::vector<GrammarElement> group;
        Quantifier quantifier = Quantifier::Once;
    };
    struct GrammarPattern {
        std::vector<GrammarElement> elements;
        robix::SourceSpan site;
    };
    std::map<std::string, GrammarPattern> grammarPatterns;
    struct QuotedSyntax {
        std::string body, scope, package;
        robix::SourceSpan site;
    };
    struct GrammarExpansion {
        std::string pattern, transformer;
        std::vector<std::string> arguments;
        std::unique_ptr<const QuotedSyntax> quote;
    };
    std::map<std::string, GrammarExpansion> grammarExpansions;
    struct SyntaxCapture {
        Value value;
        std::string externalName;
    };
    using GrammarCaptures = std::map<std::string, std::vector<SyntaxCapture>>;
    std::optional<GrammarCaptures> quotedCaptures;
    bool script = false;
    bool freestanding = false;
    std::string allocatorMode;
    bool unsafeForeignCall = false;
    bool insideUnsafeBlock = false;
    bool cleanupBody = false;
    bool hardwarePermission = false;
    bool nativeHardwareUsed = false;
    std::string inspectSession;
    std::map<std::string, std::string> callingConventions;
    enum class SectionKind { Code, ReadOnly, Writable, Zero, ThreadLocal, ThreadZero, Debug };
    struct SectionPlacement { std::string name; uint64_t alignment; };
    struct NativeData { std::string type, initializer; SectionKind kind; bool exported; };
    std::map<std::string, SectionPlacement> sectionPlacements;
    std::map<std::string, NativeData> nativeData;
    std::map<std::string, std::string> linkerBoundaries;
    std::set<std::string> retainedSymbols;
    std::set<std::string> interruptHandlers;
    std::map<std::string, std::string> assemblyOwnership;
    std::set<std::string> directForeignCalls;
    std::map<std::string, std::pair<std::string, unsigned>> dmaContracts;
    std::map<std::string, uint64_t> localMemoryBudgets;
    std::set<std::string> explicitMemoryBudgets;
    std::set<std::string> noAllocationContracts;
    std::map<std::string, std::string> growthRisks;
    std::map<std::string, uint64_t> trustedGrowthBounds;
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
        bool scopeBound = false;
        std::string elementType;
        std::string cursor;
        std::string iteratorSource;
        bool mutableIterator = false;
        std::string iteratorMapper, iteratorResult;
        std::string generator, generatorArguments;
        bool deferredRelease = false;
        std::string taskFunction;
        std::string nativeAllocator;
    };
    std::vector<Allocation> allocations;
    std::set<std::pair<std::string, size_t>> warnedTaskBindings;
    size_t allocationScope = 0;
    bool allocatorDeclared = false;
    std::map<std::string, std::pair<std::string, std::string>> allocators;
    std::set<std::string> allocatorCallbacks;
    std::set<std::string> unsafeExternals;
    std::set<std::string> unsafeFunctions;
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
        if (item.deferredRelease)
            throw robix::DiagnosticFailure(error("Cleanup005", "Release already scheduled", item.name));
        checkCellBorrow(item.name, true);
        if (item.scopeBound)
            throw robix::DiagnosticFailure(error("Ownership003", "Using resource cannot be transferred or released explicitly", item.name));
        if (item.kind == "pinned")
            throw robix::DiagnosticFailure(error("Ownership003", "Pinned storage cannot move", item.name));
        if (item.kind == "field") throw std::runtime_error("cannot transfer a borrowed resource field");
        if (&item - allocations.data() < static_cast<std::ptrdiff_t>(allocationScope))
            throw std::runtime_error("cannot transfer or release an outer allocation inside a conditional scope");
    }

    std::string ownedCellType() {
        if (freestanding || allocatorMode == "None" || allocatorMode == "External")
            throw robix::DiagnosticFailure(error("Ownership003", "System ownership unavailable",
                                                "Owned<Int32> requires the hosted system allocator"));
        expect("Owned"); expect("<");
        if (type() != "Int32")
            throw robix::DiagnosticFailure(error("Ownership003", "Unsupported owner type", "expected Owned<Int32>"));
        expect(">");
        return "$OwnedCell";
    }

    Value moveCellInput(bool manual = false, const std::string& allocator = "") {
        if (token != "Move")
            throw robix::DiagnosticFailure(error("Ownership003", "Ownership transfer requires Move", "use Move(owner)"));
        advance(); expect("(");
        const auto name = identifier();
        expect(")");
        const auto& source = liveAllocation(name);
        requireCurrentScope(source);
        if (source.kind != "cell" || source.manual != manual || source.nativeAllocator != allocator ||
            (allocator.empty() && source.release != "@free"))
            throw robix::DiagnosticFailure(error("Ownership003", "Incompatible ownership transfer",
                !allocator.empty() ? "expected an automatically managed cell created by " + allocator :
                manual ? "expected a manually managed standard cell" : "expected an automatically managed standard cell"));
        return {"$OwnedCell", source.address, "$cell:" + name};
    }

    void commitCellMove(const Value& input, const std::string& destination) {
        auto& source = liveAllocation(input.borrowedFrom.substr(6));
        requireCurrentScope(source);
        if (source.address != input.operand)
            throw robix::DiagnosticFailure(error("Ownership003", "Owner changed during evaluation", source.name));
        unregisterCleanup(source);
        source.address.clear();
        source.ownershipTrace.push_back({"Ownership transferred to " + destination, sourceSpan()});
    }

    bool cleanupRuntimeDeclared = false;
    bool mutexReleaseDeclared = false;
    bool channelRuntimeDeclared = false;

    void declareCleanupRuntime() {
        if (cleanupRuntimeDeclared) return;
        cleanupRuntimeDeclared = true;
        definitions += "%robix.cleanup = type { ptr, ptr, ptr }\n@robix.cleanup.head = internal ";
        if (!freestanding) definitions += "thread_local ";
        definitions += "global ptr null\n@robix.cleanup.unwinding = internal ";
        if (!freestanding) definitions += "thread_local ";
        definitions += R"(global i1 false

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
  %unwinding = load i1, ptr @robix.cleanup.unwinding
  br i1 %unwinding, label %nested, label %start
nested:
  ret void
start:
  store i1 true, ptr @robix.cleanup.unwinding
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
  store i1 false, ptr @robix.cleanup.unwinding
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

    static bool needsRelease(const Allocation& item) {
        return !item.address.empty() && item.kind != "field" && item.kind != "buffer" &&
            item.kind != "mutex" && item.kind != "channel" &&
            (item.kind != "iterator" || !item.release.empty());
    }

    void trackAllocation(Allocation item, const std::string& objectType = {}) {
        if (!item.origin.line) item.origin = sourceSpan();
        if (needsRelease(item)) {
            if (objectType.empty() && item.release == "@free") declareSystemAllocator();
            declareCleanupRuntime();
            auto context = item.address;
            auto action = item.release;
            if (!objectType.empty()) {
                context = reserveEntry(irType(objectType));
                storeValue({objectType, item.address}, context);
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
            if (!needsRelease(item)) continue;
            if (item.kind == "task" && warnedTaskBindings.emplace(item.origin.file, item.origin.byteStart).second) {
                auto issue = error("Async012", "Task is implicitly cancelled", "'" + item.name + "' can leave scope without being awaited or cancelled");
                issue.span = item.origin;
                issue.severity = robix::Severity::Warning;
                issue.suggestion = "Use Await(" + item.name + ") or CancelTask(" + item.name + ");";
                report(issue);
            }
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
        return word == "PinnedBuffer" || word == "Buffer" || word == "Own" || word == "Allocate" || word == "Move" || word == "CloneCell" ||
               word == "Adopt" || word == "Detach" || word == "OwnWith" || word == "AllocateWith" ||
               word == "Arena" || word == "Region" || word == "Pool" || word == "Cache" || word == "Queue" || word == "OwnedStack" ||
               word == "Share" || word == "CloneShared" || word == "Weak" || word == "LockWeak" ||
               word == "Iterate" || word == "BorrowIterate" || word == "MutIterate" || word == "MapIterate" || word == "Generate";
    }

    void trapUnless(const std::string& failed, const std::string& label, const robix::SourceSpan& site = {}) {
        const auto id = std::to_string(nextRegister++);
        instructions += "  br i1 " + failed + ", label %" + label + "Fail" + id +
                        ", label %" + label + "Okay" + id + "\n" + label + "Fail" + id + ":\n";
        runtimeFailure(label, site.line ? site : sourceSpan());
        declareCleanupRuntime();
        instructions.append(robix::ir::Unwind{});
        abortExecution(5);
        instructions += label + "Okay" + id + ":\n";
    }

    void abortExecution(int status) {
        if (freestanding) {
            terminationUsed = true;
            const auto kind = status == 5 ? "memory" : "panic";
            instructions += std::string("  call void @robix.abort.") + kind + "()\n";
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

    Value foreignString(const std::string& operation) {
        const auto text = value();
        expect(")");
        const auto bytes = literalBytes.find(text.operand);
        if ((text.type != "String" && text.type != "StringView") || bytes == literalBytes.end() ||
                bytes->second.find('\0') != std::string::npos)
            throw robix::DiagnosticFailure(error("Native007", "Invalid foreign string",
                "use a compile-time String or StringView without embedded NUL characters"));
        if (operation == "Utf8CString") return {"Ptr", text.operand};
        std::vector<uint32_t> units;
        for (size_t offset = 0; offset < bytes->second.size();) {
            uint32_t scalar = 0;
            const auto width = rx_scalar(bytes->second.data() + offset, bytes->second.size() - offset, &scalar);
            if (!width) throw robix::DiagnosticFailure(error("Native007", "Invalid foreign string", "expected valid UTF-8"));
            offset += width;
            if (scalar > 0xFFFF) {
                scalar -= 0x10000;
                units.push_back(0xD800 + (scalar >> 10));
                scalar = 0xDC00 + (scalar & 0x3FF);
            }
            units.push_back(scalar);
        }
        const auto name = "@.foreign.utf16." + std::to_string(nextRegister++);
        const auto shape = "[" + std::to_string(units.size() + 1) + " x i16]";
        definitions += name + " = private unnamed_addr constant " + shape + " [";
        for (const auto unit : units) definitions += "i16 " + std::to_string(unit) + ", ";
        definitions += "i16 0], align 2\n";
        return {"Ptr", name};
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
        const std::vector<std::string> fields{"ptr " + previous, "ptr " + diagnosticConstant(robix::nativeSymbol::displayType(function)),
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

    std::string boundedCapacity() {
        const auto capacity = typedValue("Int32");
        if (token != ",") return capacity.operand;
        advance();
        const auto previous = std::exchange(constantContext, true);
        const auto maximum = typedValue("Int32");
        constantContext = previous;
        if (!literalOperand(maximum) || std::stoll(maximum.operand) <= 0)
            throw robix::DiagnosticFailure(error("Growth002", "Invalid allocation bound", "the capacity bound must be a positive compile-time Int32"));
        if (literalOperand(capacity)) {
            const auto requested = std::stoll(capacity.operand);
            if (requested <= 0 || requested > std::stoll(maximum.operand))
                throw robix::DiagnosticFailure(error("Growth002", "Capacity exceeds its allocation bound", capacity.operand));
        } else {
            const auto aboveBound = emit("icmp ugt i32 " + capacity.operand + ", " + maximum.operand);
            const auto zero = emit("icmp eq i32 " + capacity.operand + ", 0");
            trapUnless(emit("or i1 " + aboveBound + ", " + zero), "capacityBound");
        }
        instructions += "  ; robix.heap.capacity " + maximum.operand + "\n";
        return capacity.operand;
    }

    bool initializeMemoryService(const std::string& operation, const std::string& name) {
        std::string target, argument, release, kind;
        if (operation == "Arena" || operation == "Region" || operation == "Pool" ||
            operation == "Cache" || operation == "Queue") {
            const auto capacity = boundedCapacity();
            target = "@rx_mem_group";
            declareMemoryService(target, "ptr", "i32, i32");
            argument = "i32 " + capacity + ", i32 " + (operation == "Pool" ? "1" : operation == "Cache" ? "2" : operation == "Queue" ? "3" : "0");
            release = "@rx_mem_drop_group";
            kind = operation == "Queue" ? "queue" : "group";
        } else if (operation == "OwnedStack") {
            argument = "i32 " + boundedCapacity();
            target = "@rx_mem_owned_stack";
            declareMemoryService(target, "ptr", "i32");
            release = "@rx_mem_drop_owned_stack";
            kind = "owned stack";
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
            operation == "Cache" || operation == "Queue" || operation == "OwnedStack")
            instructions += "  ; robix.heap.allocate\n";
        const auto address = emit("call ptr " + target + "(" + argument + ")");
        trapUnless(emit("icmp eq ptr " + address + ", null"), "handle");
        trackAllocation({name, address, false, {}, release, kind});
        return true;
    }

    void declareSystemAllocator() {
        if (allocatorDeclared) return;
        definitions += "declare ptr @malloc(" + irType("USize") + ")\ndeclare void @free(ptr)\n";
        allocatorDeclared = true;
    }

    std::string newCell(const Value& initial) {
        if (freestanding) throw std::runtime_error("hosted allocation in freestanding profile");
        if (allocatorMode == "None" || allocatorMode == "External")
            throw std::runtime_error("allocator policy forbids system allocation");
        const auto size = irType("USize");
        declareSystemAllocator();
        instructions += "  ; robix.heap.allocate\n";
        const auto address = emit("call ptr @malloc(" + size + " 4)");
        trapUnless(emit("icmp eq ptr " + address + ", null"), "field");
        storeValue(initial, address, 1);
        return address;
    }

    uint64_t storageAlignment() {
        uint64_t bytes = 0;
        const auto end = token.data() + token.size();
        const auto parsed = std::from_chars(token.data(), end, bytes);
        if (parsed.ec != std::errc{} || parsed.ptr != end || !bytes || bytes > 4096 || (bytes & (bytes - 1)))
            throw robix::DiagnosticFailure(error("Layout001", "Invalid storage alignment", "alignment must be a power of two up to 4096"));
        advance();
        return bytes;
    }

    void initializeAllocation(const std::string& name, uint64_t alignment = 0) {
        const auto operation = token;
        advance();
        expect("(");
        if (operation == "Generate") {
            const auto generated = referenceName(identifier());
            const auto found = generators.find(generated);
            if (found == generators.end())
                throw robix::DiagnosticFailure(error("Iteration003", "Expected a generator function", generated));
            const auto arguments = readArguments(found->second.signature);
            expect(")");
            const auto& element = found->second.signature.result;
            const auto slot = reserveEntry(irType(element));
            Allocation iterator{name, slot, false, {}, "", "iterator", {}, static_cast<int32_t>(found->second.count)};
            iterator.elementType = element;
            iterator.cursor = reserveEntry("i32");
            storeValue({"Int32", "-1"}, iterator.cursor);
            iterator.generator = generated;
            iterator.generatorArguments = methodOperands(arguments);
            iterator.iteratorResult = slot;
            const auto& layout = found->second.cleanupLayout;
            if (!layout.empty()) {
                const auto context = reserveEntry(layout);
                for (size_t index = 0; index < arguments.size(); ++index) {
                    const auto field = emit("getelementptr " + layout + ", ptr " + context + ", i32 0, i32 " + std::to_string(index));
                    storeValue(arguments[index], field);
                }
                iterator.address = context;
                iterator.release = "@" + generated + ".$generator.cleanup";
            }
            trackAllocation(std::move(iterator));
            return;
        }
        if (operation == "Iterate" || operation == "BorrowIterate" || operation == "MutIterate" || operation == "MapIterate") {
            Value sequence;
            std::string original;
            const bool exclusive = operation == "MutIterate";
            const bool mapping = operation == "MapIterate";
            if (operation == "Iterate" || mapping) sequence = concreteValue(value());
            else {
                original = identifier();
                const auto found = locals.find(original);
                if (found == locals.end() || (exclusive && !mutableSlots.count(original)))
                    throw robix::DiagnosticFailure(error("Iteration001", "Invalid iterator source", "borrow iteration requires a local, mutable for MutIterate"));
                checkBorrow(original, exclusive);
                sequence = found->second;
            }
            const auto iterable = arrayTypes.find(sequence.type);
            if (iterable == arrayTypes.end() || sequence.type.rfind("$Set$", 0) == 0 ||
                sequence.freshOwner || !sequence.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Iteration001", "Value is not iterable", "Iterate requires an array or list value"));
            const auto& [element, count] = iterable->second;
            Value mapper;
            if (mapping) {
                if (element != "Int32")
                    throw robix::DiagnosticFailure(error("Iteration002", "Invalid lazy mapping source", "MapIterate requires Int32 elements"));
                expect(",");
                mapper = typedValue("$Unary");
            }
            expect(")");
            const bool addressable = !original.empty() && mutableSlots.count(original);
            const auto slot = addressable ? mutableSlots.at(original) : reserveEntry(irType(sequence.type));
            if (!addressable) storeValue(sequence, slot);
            Allocation iterator{name, slot, false, {}, "", "iterator", {}, static_cast<int32_t>(count)};
            iterator.elementType = element;
            iterator.cursor = reserveEntry("i32");
            iterator.iteratorSource = original;
            iterator.mutableIterator = exclusive;
            if (mapping) {
                iterator.iteratorMapper = mapper.operand;
                iterator.iteratorResult = reserveEntry("i32");
            }
            storeValue({"Int32", "-1"}, iterator.cursor);
            trackAllocation(std::move(iterator));
            return;
        }
        if (operation == "CloneCell") {
            const auto owner = identifier();
            const auto& item = liveAllocation(owner);
            checkCellBorrow(owner, false);
            expect(")");
            const auto copy = loadValue("Int32", item.address, 1);
            trackAllocation({name, newCell(copy), false, {}});
            return;
        }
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
            if (token == ",") {
                advance();
                if (alignment)
                    throw robix::DiagnosticFailure(error("Layout001", "Duplicate storage alignment", "use the attribute or the Buffer alignment argument"));
                alignment = storageAlignment();
            }
            expect(")");
            if (size.operand.empty() || size.operand.find_first_not_of("-0123456789") != std::string::npos)
                throw std::runtime_error("Buffer capacity must be a compile-time Int32");
            const auto capacity = std::stoll(size.operand);
            if (capacity <= 0 || capacity > INT32_MAX)
                throw std::runtime_error("Buffer capacity must be positive");
            const auto layout = "[" + std::to_string(capacity) + " x i32]";
            const auto address = reserveEntry(layout, alignment ? std::max(alignment, uint64_t{4}) : 0);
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
            std::string allocator;
            if (custom) {
                if (!packageScope.empty()) throw std::runtime_error("managed packages cannot invoke native allocators");
                allocator = identifier();
                if (!allocators.count(allocator)) throw std::runtime_error("unknown allocator '" + allocator + "'");
                allocate = "@" + symbol(allocators.at(allocator).first);
                release = "@" + symbol(allocators.at(allocator).second);
                expect(",");
            } else {
                if (freestanding) throw std::runtime_error("hosted allocation in freestanding profile");
                if (allocatorMode == "None" || allocatorMode == "External")
                    throw std::runtime_error("allocator policy forbids system allocation");
                declareSystemAllocator();
            }
            const auto initial = typedValue("Int32");
            expect(")");
            instructions += "  ; robix.heap.allocate\n";
            const auto address = emit("call ptr " + allocate + "(" + size + " 4)");
            trapUnless(emit("icmp eq ptr " + address + ", null"), "allocation");
            storeValue(initial, address, 1);
            trackAllocation({name, address, manual, {}, release});
            allocations.back().nativeAllocator = allocator;
            return;
        }
        const auto transferSite = sourceSpan();
        const auto original = identifier();
        auto* candidate = allocation(original);
        if (candidate && candidate->kind == "pinned")
            throw robix::DiagnosticFailure(error("Ownership003", "Pinned storage cannot move", original));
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
        bool abstract = false;
        bool virtualMethod = false;
        Signature signature;
        bool sealedMethod = false;
        std::string setterField;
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
        std::string virtualRoot;
        bool abstract = false;
        bool sealed = false;
        bool structure = false;
        bool record = false;
        bool invariant = false;
        bool recoverableResult = false;
        bool packed = false;
        bool destructor = false;
        uint64_t ownedBytes = 0;
        std::vector<Signature> constructors;
    };
    std::map<std::string, std::vector<std::string>> virtualSnapshots;
    std::set<std::pair<std::string, std::string>> virtualCalls;
    std::set<std::pair<std::string, std::string>> virtualTypeTests;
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
    struct MapLayout { std::string key, element; size_t count; };
    std::map<std::string, MapLayout> mapTypes;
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
    struct NativeStorage { uint64_t size, alignment; };
    struct NativeUnion {
        NativeStorage storage;
        std::set<std::string> members;
    };
    std::map<std::string, NativeUnion> nativeUnions;
    struct Enumeration {
        std::string underlying = "Int32";
        std::map<std::string, std::string> members;
        bool flags = false;
        uint64_t mask = 0;
    };
    std::map<std::string, Enumeration> enums;
    struct UnionVariant {
        std::string name, payload;
        size_t field = 0;
    };
    struct UnionType {
        std::vector<UnionVariant> variants;
        std::vector<std::string> payloads;
    };
    std::map<std::string, UnionType> unionVariants;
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
                    robix::ir::Access access = robix::ir::Access::Ordinary, const std::string& addressType = "ptr") {
        const auto result = "%v" + std::to_string(nextRegister++);
        instructions.append(robix::ir::Load{result, {type, irType(type)}, address, alignment, access, addressType});
        return {type, result};
    }

    void storeValue(const Value& value, const std::string& address, uint64_t alignment = 0,
                    robix::ir::Access access = robix::ir::Access::Ordinary, const std::string& addressType = "ptr") {
        instructions.append(robix::ir::Store{{value.type, irType(value.type)}, value.operand,
                                             address, alignment, access, addressType});
    }

    static std::string irTypeKey(const std::string& type) {
        return robix::nativeSymbol::typeKey(type);
    }

    std::string irType(const std::string& name) {
        if (name == "$EntryArguments") return "%robix.arguments";
        if (!name.empty() && name.front() == '[') return name;
        if (nullableType(name)) {
            const auto element = name.substr(0, name.size() - 1);
            if (nullableAddress(element)) return irType(element);
            const auto layout = "%optional." + irTypeKey(element);
            if (optionalLayouts.insert(layout).second)
                definitions += layout + " = type { i1, " + irType(element) + " }\n";
            return layout;
        }
        if (name == "$ArgumentPack") return "{ ptr, i32 }";
        if (name == "$OwnedCell" || name == "$Channel") return "ptr";
        if (const auto array = arrayTypes.find(name); array != arrayTypes.end())
            return "[" + std::to_string(array->second.second) + " x " + irType(array->second.first) + "]";
        if (mapTypes.count(name)) return "%collection." + name;
        if (exitCodeType(name)) return "ptr";
        if (const char *primitive = rx_kernel_type(name.c_str())) return primitive;
        if (unionVariants.count(name)) return "%union." + name;
        if (const auto enumeration = enums.find(name); enumeration != enums.end())
            return irType(enumeration->second.underlying);
        if (interfaces.count(name)) return "%interface." + name;
        if (name.rfind("$Ticket:", 0) == 0) return "i32";
        if (name.rfind("$Retention:", 0) == 0) return "i64";
        if (rawPointerType(name)) return pointerAddressSpace(name) ? "ptr addrspace(1)" : "ptr";
        if (name.rfind("$Ref:", 0) == 0 || name.rfind("$MutRef:", 0) == 0) return "ptr";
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
            const auto extension = modifierSyntax.find(syntaxKey(token));
            const auto word = extension == modifierSyntax.end() ?
                std::find_if(rules.begin(), rules.end(), [&](const auto& rule) { return contextual(rule.first); }) :
                rules.find(extension->second);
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
            if (extension == modifierSyntax.end()) contextualKeyword(name);
            else expandSyntax(extension->first, name, [&] { advance(); return true; });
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

    void requireLanguageSyntax(const robix::LanguageSyntax& entry, const robix::SourceSpan& site) const {
        using Status = robix::SyntaxStatus;
        const auto& scope = importScope();
        const auto spelling = std::string(entry.spelling);
        const auto domain = std::string(robix::languagePackage) + "." + std::string(entry.domain);
        const bool enabled = scope.languageSyntax.count(spelling) || scope.profile == ImportScope::Profile::Standard ||
            (scope.profile == ImportScope::Profile::Compatibility && entry.status == Status::Legacy);
        if (entry.status == Status::Extension && !syntaxKey(spelling).empty()) return;
        if (entry.status == Status::Legacy && enabled) return;
        auto issue = error(enabled ? "Syntax006" : "Syntax005",
                           enabled ? "Package syntax is unavailable in this bootstrap" : "Package syntax requires activation",
                           entry.status == Status::Staged ?
                               spelling + " syntax requires its execution feature in " + domain :
                               spelling + " requires Import Syntax " + domain + ";");
        issue.span = site;
        if (!enabled) issue.suggestion = "Add Import Syntax " + domain + "; to the source preamble.";
        throw robix::DiagnosticFailure(std::move(issue));
    }

    void requireLegacySyntax(const std::string& spelling) const {
        if (const auto* entry = robix::syntaxRegistration(spelling);
            entry && entry->status == robix::SyntaxStatus::Legacy)
            requireLanguageSyntax(*entry, sourceSpan());
    }

    void diagnoseLanguageSyntax(const std::string& spelling, const robix::SourceSpan& site) const {
        if (const auto* entry = robix::syntaxRegistration(spelling);
            entry && entry->status != robix::SyntaxStatus::GrammarPart)
            requireLanguageSyntax(*entry, site);
    }

    void diagnoseLanguageSyntax() const {
        if (const auto* entry = robix::syntaxRegistration(token);
            entry && entry->status != robix::SyntaxStatus::GrammarPart)
            requireLanguageSyntax(*entry, sourceSpan());
    }

    template<class Parse>
    auto expandSyntax(const std::string& key, const std::string& canonical, Parse parse) -> decltype(parse()) {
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
        for (auto& budget : evaluationBudgets) {
            if (!budget.stepsLeft)
                throw robix::DiagnosticFailure(error("Binding005", "CompileTime evaluation step budget exceeded", budget.name));
            --budget.stepsLeft;
        }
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
            if (expected == ";" && !activeFunction.empty() && !constantBody && !cleanupBody && !syntaxDepth &&
                recoveredSyntax.size() < 8 &&
                (token == "Var" || token == "Let" || token == "Mut" || token == "Return" || token == "If" || token == "While")) {
                issue.suggestion = "Insert a semicolon before this statement.";
                recoveredSyntax.push_back(std::move(issue));
                return;
            }
            if (expected == ";" || expected == ")" || expected == "}")
                issue.suggestion = "Insert '" + expected + "' before " + actual + ".";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        advance();
    }

    static std::string specializationName(const std::string& name, const std::vector<std::string>& arguments) {
        return robix::nativeSymbol::specialization(name, arguments);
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
        const auto instance = specializationName(name, arguments);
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
        auto savedException = std::exchange(caughtException, {});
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
        caughtException = std::move(savedException);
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
            if (name == "Integer" || name == "Copyable" || name == "Cloneable" || name == "Transferable" ||
                name == "ThreadSafe" || name == "Class" || name == "Struct") advance();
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
        if (!contextual("Where")) return;
        contextualKeyword("Where");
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
                constraint == "Copyable" ? copyableType(argument) :
                constraint == "Cloneable" ? cloneableType(argument) :
                constraint == "Transferable" || constraint == "ThreadSafe" ? transferableType(argument, constraint == "ThreadSafe") :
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
        if (name == "Byte") return "UInt8";
        if (activePackage == "Robix.Interop") {
            if (abiTarget == "LinuxARM64" || abiTarget == "BareMetalARM64") {
                if (name == "NativeCLong") return "Int64";
                if (name == "NativeCULong") return "UInt64";
                if (name == "NativeCWChar") return "UInt32";
                if (name == "NativeCChar") return "UInt8";
            }
#if defined(_WIN32)
            if (name == "NativeCLong") return "Int32";
            if (name == "NativeCULong") return "UInt32";
            if (name == "NativeCWChar") return "UInt16";
#else
            if (name == "NativeCLong") return "Int64";
            if (name == "NativeCULong") return "UInt64";
            if (name == "NativeCWChar") return ROBIX_C_BOOL_ZERO_EXTEND ? "Int32" : "UInt32";
#endif
            if (name == "NativeCChar") {
#if !defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
                return "UInt8";
#else
                return "Int8";
#endif
            }
        }
        const auto alias = typeAliases.find(name);
        return alias == typeAliases.end() ? name : alias->second;
    }

    std::string registerArray(const std::string& element, uint64_t count, const std::string& kind = "$Array$") {
        auto leaf = element;
        auto total = count;
        bool fixed = kind == "$Array$";
        while (arrayTypes.count(leaf)) {
            const auto& layer = arrayTypes.at(leaf);
            fixed = fixed && leaf.rfind("$Array$", 0) == 0;
            total *= layer.second;
            if (total > 1024)
                throw robix::DiagnosticFailure(error("Type004", "Invalid array length", "nested arrays support up to 1024 elements"));
            leaf = layer.first;
        }
        const auto aggregate = classes.find(leaf);
        const bool inlineRecord = fixed && aggregate != classes.end() && aggregate->second.structure;
        if (!constantScalar(leaf) && !rawPointerType(leaf) && !enums.count(leaf) && !inlineRecord)
            throw robix::DiagnosticFailure(error("Type004", "Invalid array element type",
                "fixed arrays support scalars, structs, and nested fixed arrays"));
        const auto name = kind + std::to_string(count) + "$" + irTypeKey(element);
        arrayTypes.emplace(name, std::make_pair(element, count));
        return name;
    }

    std::string arrayType(const std::string& kind = "$Array$") {
        expect("<");
        const auto element = type();
        expect(",");
        const auto count = collectionLength(kind == "$Array$" ? 1 : 0, kind == "$Set$" ? 64 : 1024);
        expect(">");
        if (kind == "$Set$" && !collectionKeyType(element))
            throw robix::DiagnosticFailure(error("Collection001", "Invalid set element", element));
        return registerArray(element, count, kind);
    }

    uint64_t collectionLength(uint64_t minimum, uint64_t maximum) {
        const auto invalid = [&] {
            return robix::DiagnosticFailure(error("Type004", "Invalid collection length",
                "expected an integer literal from " + std::to_string(minimum) + " to " + std::to_string(maximum)));
        };
        if (robix::lex(token, 0).kind != robix::TokenKind::IntegerLiteral) throw invalid();
        const auto count = std::stoull(parsedLiteral("UInt64", token, false, tokenStart, position).operand);
        if (count < minimum || count > maximum) throw invalid();
        advance();
        return count;
    }

    Value arrayLiteral(const std::string& context, const std::string& kind = "$Array$", const std::string& close = "]") {
        if (kind == "$List$" && token == "For") return listComprehension(context);
        requireLegacySyntax("CollectionLiteral");
        const bool set = kind == "$Set$";
        const auto target = context.rfind(kind, 0) == 0 ? arrayTypes.find(context) : arrayTypes.end();
        const auto capacity = target == arrayTypes.end() ? (set ? uint64_t{64} : uint64_t{1024}) : target->second.second;
        auto element = target == arrayTypes.end() ? std::string{} : target->second.first;
        std::vector<Value> items;
        if (token == close) {
            if (target == arrayTypes.end() || capacity)
                throw robix::DiagnosticFailure(error("Type004", "Empty collection literal", "provide a zero-length list or set type"));
            advance();
            return {context, "zeroinitializer"};
        }
        for (;;) {
            if (items.size() == capacity)
                throw robix::DiagnosticFailure(error("Type004", "Too many array elements", "literal exceeds its fixed array length"));
            auto item = element.empty() ? concreteValue(value()) : typedValue(element);
            if (item.freshOwner || !item.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Type004", "Invalid array element", "array elements must be copyable values"));
            if (set) {
                if (!collectionKeyType(item.type))
                    throw robix::DiagnosticFailure(error("Collection001", "Invalid set element", item.type));
                for (const auto& previous : items) checkCollectionUniqueness(previous, item, "set element", "duplicateSetElement");
            }
            element = item.type;
            items.push_back(std::move(item));
            if (token == close) break;
            expect(",");
        }
        expect(close);
        if (target != arrayTypes.end() && items.size() != capacity)
            throw robix::DiagnosticFailure(error("Type004", "Wrong number of array elements", "literal must initialize every element"));
        auto type = registerArray(element, items.size(), kind);
        const auto layout = irType(type), elementLayout = irType(element);
        std::string operand = "poison";
        for (size_t index = 0; index < items.size(); ++index)
            operand = emit("insertvalue " + layout + " " + operand + ", " + elementLayout + " " +
                           items[index].operand + ", " + std::to_string(index));
        return {std::move(type), std::move(operand)};
    }

    Value listComprehension(const std::string& context) {
        requireLegacySyntax("Comprehension");
        expect("For"); expect("(");
        const auto binding = identifier();
        if (locals.count(binding) || allocation(binding))
            throw robix::DiagnosticFailure(error("Collection003", "Duplicate comprehension binding", binding));
        expect("In");
        const auto input = concreteValue(value());
        expect(")"); expect("=>");
        const auto sequence = arrayTypes.find(input.type);
        if (sequence == arrayTypes.end() || input.type.rfind("$Set$", 0) == 0)
            throw robix::DiagnosticFailure(error("Collection003", "Invalid comprehension source", "expected a fixed array or list"));
        const auto& [element, count] = sequence->second;
        const auto inputStorage = reserveEntry(irType(input.type));
        storeValue(input, inputStorage);
        const auto cursor = reserveEntry("i32");
        storeValue({"Int32", "0"}, cursor);
        const auto id = std::to_string(nextRegister++);
        const auto test = "comprehensionTest" + id, body = "comprehensionBody" + id, done = "comprehensionEnd" + id;
        instructions += "  br label %" + test + "\n" + test + ":\n";
        const auto index = loadValue("Int32", cursor);
        const auto active = emit("icmp ult i32 " + index.operand + ", " + std::to_string(count));
        instructions.append(robix::ir::ConditionalBranch{active, body, done});
        instructions += body + ":\n  ; robix.loop.begin\n";
        const auto address = emit("getelementptr " + irType(element) + ", ptr " + inputStorage + ", i32 " + index.operand);
        locals.emplace(binding, loadValue(element, address));
        const auto target = context.rfind("$List$", 0) == 0 ? arrayTypes.find(context) : arrayTypes.end();
        const ConditionalExpression conditional(conditionalExpressionDepth);
        const auto result = target == arrayTypes.end() ? concreteValue(value()) : typedValue(target->second.first);
        locals.erase(binding);
        expect("]");
        if (result.freshOwner || !result.borrowedFrom.empty())
            throw robix::DiagnosticFailure(error("Collection003", "Invalid comprehension result", "expected a copyable element"));
        const auto type = registerArray(result.type, count, "$List$");
        const auto output = reserveEntry(irType(type));
        const auto slot = emit("getelementptr " + irType(result.type) + ", ptr " + output + ", i32 " + index.operand);
        storeValue(result, slot);
        storeValue({"Int32", emit("add i32 " + index.operand + ", 1")}, cursor);
        instructions += "  ; robix.loop.end\n  br label %" + test + "\n" + done + ":\n";
        return count ? loadValue(type, output) : Value{type, "zeroinitializer"};
    }

    bool collectionKeyType(const std::string& type) const {
        return integerWidth(type) || type == "Bool" || type == "Char" || enums.count(type);
    }

    void checkCollectionUniqueness(const Value& previous, const Value& current,
                                   const std::string& role, const std::string& check) {
        if (literalOperand(previous) && literalOperand(current)) {
            if (previous.operand == current.operand)
                throw robix::DiagnosticFailure(error("Collection002", "Duplicate " + role, current.operand));
            return;
        }
        trapUnless(equalValues(previous, current).operand, check);
    }

    std::string registerMap(const std::string& key, const std::string& element, size_t count) {
        if (!collectionKeyType(key) || (!constantScalar(element) && !enums.count(element)))
            throw robix::DiagnosticFailure(error("Collection001", "Invalid map types", "use integer, Boolean, character, or enum keys and scalar values"));
        const auto size = std::to_string(count);
        const auto name = "$Map$" + size + "$" + std::to_string(key.size()) + "$" + key + "$" + element;
        if (mapTypes.emplace(name, MapLayout{key, element, count}).second)
            definitions += irType(name) + " = type { [" + size + " x " + irType(key) + "], [" + size + " x " + irType(element) + "] }\n";
        return name;
    }

    Value mapLiteral(const std::string& context) {
        requireLegacySyntax("CollectionLiteral");
        expect("{");
        const auto target = mapTypes.find(context);
        auto keyType = target == mapTypes.end() ? std::string{} : target->second.key;
        auto elementType = target == mapTypes.end() ? std::string{} : target->second.element;
        std::vector<std::pair<Value, Value>> entries;
        if (token == "}") {
            if (target == mapTypes.end() || target->second.count)
                throw robix::DiagnosticFailure(error("Collection001", "Empty map literal", "provide a zero-length Map type"));
            advance();
            return {context, "zeroinitializer"};
        }
        for (;;) {
            if (entries.size() == 64)
                throw robix::DiagnosticFailure(error("Collection001", "Map entry limit", "map literals support up to 64 entries"));
            auto key = keyType.empty() ? concreteValue(value()) : typedValue(keyType);
            if (!collectionKeyType(key.type) || key.freshOwner || !key.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Collection001", "Invalid map key", key.type));
            keyType = key.type;
            if (token == "=>")
                throw robix::DiagnosticFailure(error("Collection004", "Invalid map entry separator",
                    "separate a map key and value with ':'; '=>' introduces a function body"));
            expect(":");
            auto element = elementType.empty() ? concreteValue(value()) : typedValue(elementType);
            if (element.freshOwner || !element.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Collection001", "Invalid map element", element.type));
            elementType = element.type;
            for (const auto& entry : entries) checkCollectionUniqueness(entry.first, key, "map key", "duplicateMapKey");
            entries.emplace_back(std::move(key), std::move(element));
            if (token == "}") break;
            expect(",");
        }
        expect("}");
        const auto type = registerMap(keyType, elementType, entries.size());
        const auto layout = irType(type);
        std::string result = "zeroinitializer";
        for (size_t index = 0; index < entries.size(); ++index) {
            const auto& [key, element] = entries[index];
            result = emit("insertvalue " + layout + " " + result + ", " + irType(key.type) + " " + key.operand + ", 0, " + std::to_string(index));
            result = emit("insertvalue " + layout + " " + result + ", " + irType(element.type) + " " + element.operand + ", 1, " + std::to_string(index));
        }
        return {type, result};
    }

    Value mapLookup() {
        expect("(");
        const auto map = concreteValue(value());
        const auto found = mapTypes.find(map.type);
        if (found == mapTypes.end())
            throw robix::DiagnosticFailure(error("Collection001", "MapGet requires a map", map.type));
        const auto& mapLayout = found->second;
        expect(",");
        const auto key = typedValue(mapLayout.key);
        expect(")");
        const auto layout = irType(map.type), elementType = irType(mapLayout.element);
        std::string present = "false", result = "zeroinitializer";
        for (size_t index = 0; index < mapLayout.count; ++index) {
            const auto suffix = std::to_string(index);
            const Value candidate{mapLayout.key, emit("extractvalue " + layout + " " + map.operand + ", 0, " + suffix)};
            const auto match = equalValues(candidate, key).operand;
            const auto element = emit("extractvalue " + layout + " " + map.operand + ", 1, " + suffix);
            result = emit("select i1 " + match + ", " + elementType + " " + element + ", " + elementType + " " + result);
            present = emit("or i1 " + present + ", " + match);
        }
        trapUnless(emit("xor i1 " + present + ", true"), "missingMapKey");
        return {mapLayout.element, result};
    }

    Value setContains() {
        expect("(");
        const auto set = concreteValue(value());
        if (set.type.rfind("$Set$", 0) != 0)
            throw robix::DiagnosticFailure(error("Collection001", "SetContains requires a set", set.type));
        expect(",");
        const auto key = typedValue(arrayTypes.at(set.type).first);
        expect(")");
        return {"Bool", setMembership(structuralFields(set), key)};
    }

    std::string setMembership(const std::vector<Value>& entries, const Value& key) {
        std::string present = "false";
        for (const auto& item : entries) present = emit("or i1 " + present + ", " + equalValues(item, key).operand);
        return present;
    }

    std::string type(bool allowVoid = false, bool allowInterface = false, bool allowOwner = false,
                     bool allowBorrow = false, bool allowNever = false) {
        if (token != parameterType && !typeBindings.count(token)) {
            const auto extension = typeSyntax.find(syntaxKey(token));
            if (extension != typeSyntax.end())
                return expandSyntax(extension->first, extension->second, [&] {
                    return type(allowVoid, allowInterface, allowOwner, allowBorrow, allowNever);
                });
        }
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
        if (name == "Mut" && token == "Ref") { name = "MutRef"; advance(); }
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
        } else if (name == "List" && token == "<") {
            name = arrayType("$List$");
        } else if (name == "Set" && token == "<") {
            name = arrayType("$Set$");
        } else if (name == "Map" && token == "<") {
            advance();
            const auto key = type();
            expect(",");
            const auto element = type();
            expect(",");
            const auto length = collectionLength(0, 64);
            expect(">");
            name = registerMap(key, element, length);
        } else if (name == "Ptr" && token == "<") {
            advance();
            const auto element = type();
            name = pointerType(element, optionalAddressSpace());
            expect(">");
        } else if (typeBindings.count(name)) {
            name = typeBindings.at(name);
        } else if (!parameterType.empty() && name == parameterType) {
            name = "$T";
        } else {
            name = resolveTypeAlias(referenceName(std::move(name)));
            if (typeTemplates.count(name)) name = specialize(name);
            if (!rx_kernel_type(name.c_str()) && !exitCodeType(name) && !classes.count(name) &&
                !enums.count(name) && !unionVariants.count(name) && !nativeUnions.count(name) && !interfaces.count(name) &&
                !arrayTypes.count(name) && !mapTypes.count(name) && !nullableType(name) &&
                !rawPointerType(name) && name != "$Unary") {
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
        if (token == "??" || token == "?.") {
            auto issue = error("Type004", "Expression operator in type position", "only a single '?' is a nullable type suffix");
            issue.suggestion = "Finish the type annotation before writing a coalescing or safe-member expression.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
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
        return (rawPointerType(type) && !nullableType(type)) || textType(type);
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
        if (nullableAddress(value.type)) {
            auto result = value;
            result.type = type;
            return result;
        }
        const auto layout = irType(type);
        const auto present = emit("insertvalue " + layout + " poison, i1 true, 0");
        return {type, emit("insertvalue " + layout + " " + present + ", " +
            irType(value.type) + " " + value.operand + ", 1")};
    }

    std::string optionalPresent(const Value& value) {
        if (nullableAddress(value.type.substr(0, value.type.size() - 1)))
            return emit("icmp ne " + irType(value.type) + " " + value.operand + ", null");
        return emit("extractvalue " + irType(value.type) + " " + value.operand + ", 0");
    }

    Value optionalPayload(const Value& value) {
        const auto inner = value.type.substr(0, value.type.size() - 1);
        if (nullableAddress(inner)) {
            auto result = value;
            result.type = inner;
            return result;
        }
        return {inner, emit("extractvalue " + irType(value.type) + " " + value.operand + ", 1")};
    }

    Value requirePresent(const Value& value) {
        const auto present = optionalPresent(value);
        trapUnless(emit("xor i1 " + present + ", true"), "nullable");
        return optionalPayload(value);
    }

    static unsigned integerWidth(const std::string& type) {
        if (!rx_kernel_type(type.c_str())) return 0;
        if (type == "ISize" || type == "USize") return ROBIX_TARGET_POINTER_BITS;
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
        for (const auto& iterator : allocations)
            if (!iterator.address.empty() && iterator.iteratorSource == name && (exclusive || iterator.mutableIterator))
                throw robix::DiagnosticFailure(error("Borrow001", "Iterator conflicts with access",
                    "conflicting access to borrowed binding '" + name + "' through '" + iterator.name + "'"));
        for (const auto& binding : locals)
            if (binding.second.borrowedFrom == name &&
                (exclusive || mutableReference(binding.second)))
                throw robix::DiagnosticFailure(error("Borrow001", "Borrow conflicts with access",
                    "conflicting access to borrowed binding '" + (name.rfind("$cell:", 0) == 0 ? name.substr(6) : name) +
                    "' through '" + binding.first + "'"));
    }

    size_t lastLocalUse(const std::string& name, size_t declaration) {
        auto last = declaration;
        size_t braces = 0;
        bool crossTestSection = testSection && blockDepth == 0;
        for (size_t offset = tokenStart; offset < source.size();) {
            // Treat uses as unresolved when lookahead would exhaust the analysis budget.
            if (localUseLookahead == 500000) return SIZE_MAX;
            ++localUseLookahead;
            const auto item = robix::lex(source, offset);
            offset = item.end;
            if (item.kind == robix::TokenKind::Invalid) return SIZE_MAX;
            if (item.kind == robix::TokenKind::OpenBrace) ++braces;
            if (item.kind == robix::TokenKind::CloseBrace) {
                if (braces) --braces;
                else if (crossTestSection) crossTestSection = false;
                else break;
            }
            if (item.kind == robix::TokenKind::Identifier && item.end - item.start == name.size() &&
                source.compare(item.start, name.size(), name) == 0)
                last = item.start;
        }
        return last;
    }

    void retireDeadBorrows() {
        for (auto& binding : locals) {
            auto& local = binding.second;
            if (local.borrowedFrom.empty() || local.lastBorrowUse >= tokenStart) continue;
            // A loan declared outside an active loop can be used again after a backedge.
            if (std::any_of(loopTargets.begin(), loopTargets.end(), [&](const LoopTarget& loop) {
                    return local.borrowOrigin < loop.sourceStart && local.lastBorrowUse >= loop.sourceStart;
                })) continue;
            local = {"$EndedBorrow", ""};
        }
    }

    bool copyableType(const std::string& type) const {
        if (type == "$OwnedCell" || type.rfind("$Ref:", 0) == 0 || type.rfind("$MutRef:", 0) == 0)
            return false;
        const auto cls = classes.find(type);
        return cls == classes.end() || !cls->second.destructor;
    }

    bool cloneableType(const std::string& type) const {
        if (type == "$T") {
            const auto constraints = functionConstraints.find(activeFunction);
            return constraints != functionConstraints.end() && constraints->second.count("Cloneable");
        }
        if (constantScalar(type) || textType(type) || enums.count(type)) return true;
        if (nullableType(type)) return cloneableType(type.substr(0, type.size() - 1));
        const auto array = arrayTypes.find(type);
        if (array != arrayTypes.end()) return cloneableType(array->second.first);
        const auto cls = classes.find(type);
        return cls != classes.end() && cls->second.structure && !cls->second.destructor &&
            std::all_of(cls->second.fields.begin(), cls->second.fields.end(), [&](const Field& field) {
                return field.padding || (field.ownership.empty() && cloneableType(field.type));
            });
    }

    bool transferableType(const std::string& type, bool shared = false) const {
        if (type == "$T") {
            const auto inferred = functionConstraints.find(activeFunction);
            return inferred != functionConstraints.end() && (inferred->second.count("ThreadSafe") ||
                (!shared && inferred->second.count("Transferable")));
        }
        if (constantScalar(type) || enums.count(type)) return true;
        if (type == "$OwnedCell") return !shared;
        if (nullableType(type)) return transferableType(type.substr(0, type.size() - 1), shared);
        const auto array = arrayTypes.find(type);
        if (array != arrayTypes.end()) return transferableType(array->second.first, shared);
        const auto sum = unionVariants.find(type);
        if (sum != unionVariants.end())
            return std::all_of(sum->second.variants.begin(), sum->second.variants.end(), [&](const UnionVariant& variant) {
                return variant.payload.empty() || transferableType(variant.payload, shared);
            });
        const auto cls = classes.find(type);
        return cls != classes.end() && cls->second.structure && !cls->second.destructor &&
            std::all_of(cls->second.fields.begin(), cls->second.fields.end(), [&](const Field& field) {
                return field.padding || (field.ownership.empty() && (!shared || !field.writable) &&
                                         transferableType(field.type, shared));
            });
    }

    void requireCopyableType(const std::string& type) {
        if (type != "$OwnedCell" && type.rfind("$Ref:", 0) != 0 && type.rfind("$MutRef:", 0) != 0 && !copyableType(type))
            throw std::runtime_error("destructible objects require an inferred local owner");
    }

    void declareCallable() {
        if (callableDeclared) return;
        definitions += "%callable = type { ptr, i32 }\n";
        callableDeclared = true;
    }

    Value callable(const std::string& name, const std::string& capture, bool bound) {
        if (unsafeFunctions.count(name))
            throw robix::DiagnosticFailure(error("Unsafe001", "Unsafe function cannot become a safe callable", name));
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
        if (cls.record) {
            Signature signature;
            for (const auto& field : cls.fields) {
                signature.names.push_back(field.name);
                signature.parameters.push_back(field.type);
            }
            const auto arguments = readArguments(signature);
            std::string object = "zeroinitializer";
            for (size_t index = 0; index < arguments.size(); ++index) {
                const auto& value = arguments[index];
                object = emit("insertvalue " + irType(name) + " " + object + ", " + irType(value.type) +
                              " " + value.operand + ", " + std::to_string(index));
            }
            return object;
        }
        if (cls.constructors.empty()) return aggregate(name, cls);
        std::vector<Value> arguments;
        size_t selected = 0;
        if (cls.constructors.size() == 1) {
            arguments = readArguments(cls.constructors.front());
        } else {
            expect("(");
            std::vector<std::string> types;
            while (token != ")") {
                arguments.push_back(token == "Move" ? moveCellInput() : value());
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
        for (const auto& arg : arguments)
            if (arg.type == "$OwnedCell") commitCellMove(arg, name + ".Constructor");
        return emit("call " + irType(name) + " @" + robix::nativeSymbol::constructor(name, selected) +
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
            if (!field.ownership.empty() && token == "Move")
                initializers.push_back(moveCellInput(field.ownership == "Manual"));
            else initializers.push_back(typedValue(field.ownership.empty() ? field.type : "Int32"));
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
                std::string address;
                if (field.type == "$OwnedCell") {
                    commitCellMove(field, name + "." + declaration.name);
                    address = field.operand;
                } else address = newCell(field);
                trackAllocation({declaration.name, address, false, {}, "@free", "constructionField"});
                field = {"Ptr", address};
            }
            object = emit("insertvalue " + layout + " " + object + ", " + irType(field.type) +
                          " " + field.operand + ", " + std::to_string(index));
        }
        return object;
    }

    void requireHardware(const std::string& operation) {
        if (!hardwarePermission) {
            auto issue = error("Unsafe002", "Hardware permission required", operation + " requires Permit Hardware");
            issue.suggestion = "Declare Permit Hardware in the application and select a native target.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        nativeHardwareUsed = true;
    }

    static bool atomicType(const std::string& element) {
        const auto width = integerWidth(element);
        return width == 8 || width == 16 || width == 32 || width == 64;
    }

    std::string atomicAccess(const Value& pointer, const std::string& element) {
        if (!atomicType(element))
            throw robix::DiagnosticFailure(error("Atomic002", "Unsupported atomic pointee",
                "expected an 8-, 16-, 32-, or 64-bit integer"));
        const auto alignment = integerWidth(element) / 8;
        const auto native = irType("USize");
        if (alignment > 1) {
            const auto bits = emit("ptrtoint ptr " + pointer.operand + " to " + native);
            const auto low = emit("and " + native + " " + bits + ", " + std::to_string(alignment - 1));
            trapUnless(emit("icmp ne " + native + " " + low + ", 0"), "atomicAlignment");
        }
        instructions += "  ; robix.native.atomic\n";
        return ", align " + std::to_string(alignment);
    }

    std::string atomicOrdering(const std::string& operation) {
        if (token == ")") return "seq_cst";
        if (operation != "MemoryBarrier") expect(",");
        const auto order = identifier();
        if (order == "SequentiallyConsistent") return "seq_cst";
        if (order == "Relaxed" && operation != "MemoryBarrier") return "monotonic";
        if (order == "Acquire" && operation != "AtomicStore") return "acquire";
        if (order == "Release" && operation != "AtomicLoad" && operation != "CompareExchangeFailure") return "release";
        if (order == "AcquireRelease" && operation != "AtomicLoad" && operation != "AtomicStore" &&
            operation != "CompareExchangeFailure") return "acq_rel";
        throw robix::DiagnosticFailure(error("Atomic001", "Invalid atomic memory ordering", order + " is unavailable for " + operation));
    }

    std::pair<std::string, std::string> compareExchangeOrders() {
        if (token == ")") return {"seq_cst", "seq_cst"};
        auto success = atomicOrdering("AtomicCompareExchange");
        if (token != ",")
            throw robix::DiagnosticFailure(error("Atomic001", "Missing compare-exchange failure order",
                "provide both success and failure orders"));
        auto failure = atomicOrdering("CompareExchangeFailure");
        const bool valid = failure == "monotonic" || success == "seq_cst" ||
                           (failure == "acquire" && (success == "acquire" || success == "acq_rel"));
        if (!valid)
            throw robix::DiagnosticFailure(error("Atomic001", "Invalid compare-exchange failure order",
                "failure ordering cannot be stronger than success ordering"));
        return {std::move(success), std::move(failure)};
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
        const auto site = sourceSpan();
        requireLegacySyntax("Asm");
        requireHardware("Asm");
        expect("Asm");
        std::string text;
        if (token == "{") {
            advance();
            while (token != "}") {
                if (!text.empty()) text += "; ";
                const auto instruction = assemblyString();
                if (instruction.empty())
                    throw robix::DiagnosticFailure(error("Assembly001", "Empty assembly block instruction", "provide an instruction string"));
                text += instruction;
                expect(";");
                if (text.size() > 4096)
                    throw robix::DiagnosticFailure(error("Assembly001", "Assembly block exceeds 4096 bytes", "split the template into smaller blocks"));
            }
            if (text.empty())
                throw robix::DiagnosticFailure(error("Assembly001", "Empty assembly block", "provide an instruction string"));
            expect("}"); expect("(");
        } else {
            expect("(");
            text = assemblyString();
            expect(",");
        }
        const auto constraints = assemblyString();
        expect(",");
        const auto effects = token;
        advance();
        expect(",");
        if (token != "NoOwnership") {
            auto issue = error("Assembly001", "Invalid inline assembly ownership contract",
                               "inline Asm requires NoOwnership; use an assembly allocator contract");
            issue.span = site;
            throw robix::DiagnosticFailure(issue);
        }
        advance();
        const auto assembly = [&] {
            try {
                AssemblyExtension operation(constraints, effects, !statement);
                if (text.size() > 4096 || text.find_first_not_of(" \t\r\n;") == std::string::npos)
                    throw std::runtime_error("provide a nonempty assembly template of at most 4096 bytes");
                const auto host = robix::hostFolder();
                const bool x64 = abiTarget.empty() ? host == "WindowsX64" || host == "LinuxX64"
                                                    : abiTarget == "BareMetalX64";
                operation.verifyTemplate(text, x64);
                return operation;
            } catch (const std::runtime_error& failure) {
                auto issue = error("Assembly002", "Invalid inline assembly instruction or contract", failure.what());
                issue.span = site;
                throw robix::DiagnosticFailure(issue);
            }
        }();
        if (assembly.memory) instructions += "  ; robix.native.unsynchronized\n";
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
        std::replace(text.begin(), text.end(), '\r', ' ');
        std::replace(text.begin(), text.end(), '\n', ';');
        const auto call = std::string("call ") + (statement ? "void" : "i32") +
            " asm sideeffect alignstack \"" + text + "\", \"" + constraints + "\"(" + arguments + ")";
        if (!statement) return {"Int32", emit(call)};
        instructions += "  " + call + "\n";
        return {"Void", ""};
    }

    static bool rawExpressionName(const std::string& name) {
        static const std::set<std::string> names = {"Address", "Load", "LoadAligned", "LoadUnaligned", "Offset", "AddressFrom", "AddressOf",
            "FunctionAddress", "BufferAddress", "InterruptAddress", "DmaTransfer", "CallNative", "DeviceLoad",
            "Utf8CString", "Utf16CString",
            "AtomicLoad", "AtomicExchange", "AtomicCompareExchange",
            "AtomicAdd", "AtomicSubtract", "AtomicAnd", "AtomicOr", "AtomicXor", "PointerTo"};
        return names.count(name) != 0;
    }

    static bool rawStatementName(const std::string& name) {
        return name == "Store" || name == "StoreAligned" || name == "StoreUnaligned" || name == "DeviceStore" || name == "AtomicStore" ||
               name == "MemoryBarrier" || name == "SimdAdd4";
    }

    void requireUnsafeContext() const {
        if (!loading.empty() || !packageScope.empty())
            throw robix::DiagnosticFailure(error("Unsafe003", "Unsafe operations are unavailable in managed packages",
                "managed packages cannot use raw Unsafe operations"));
    }

    [[noreturn]] void unsafeBoundaryRequired(const std::string& operation, const robix::SourceSpan& site) const {
        auto issue = error("Unsafe001", "Unsafe boundary required", operation + " requires Unsafe");
        issue.span = site;
        issue.suggestion = "Wrap the operation in Unsafe(...) or an Unsafe block.";
        throw robix::DiagnosticFailure(std::move(issue));
    }

    static bool rawPointerType(const std::string& type) {
        return type == "Ptr" || type == "Ptr?" || type.rfind("$Ptr$", 0) == 0;
    }

    unsigned optionalAddressSpace() {
        if (token != ",") return 0;
        advance();
        if (token != "0" && token != "1")
            throw robix::DiagnosticFailure(error("Pointer003", "Unsupported native address space", "expected address space 0 or 1"));
        const auto space = token == "1" ? 1u : 0u;
#if !defined(_M_X64) && !defined(__x86_64__)
        if (space)
            throw robix::DiagnosticFailure(error("Pointer003", "Unsupported native address space", "address space 1 requires x86-64"));
#endif
        advance();
        return space;
    }

    static unsigned pointerAddressSpace(const std::string& type) {
        return type.rfind("$Ptr$1$", 0) == 0 ? 1u : 0u;
    }

    std::string pointerType(const std::string& element, unsigned space = 0) const {
        if (element == "$T" || element == "$Unary")
            throw robix::DiagnosticFailure(error("Pointer002", "Invalid pointer element type", "expected a concrete native layout"));
        return "$Ptr$" + std::to_string(space) + "$" + element + "$";
    }

    static std::string pointerElement(const std::string& type) {
        return type == "Ptr" ? "Int32" : type.substr(7, type.size() - 8);
    }

    void checkPointerLifetime(const Value& pointer) {
        if (!pointer.pointerOrigin) return;
        const auto& origin = *pointer.pointerOrigin;
        const auto* storage = allocation(origin.owner);
        if (!storage || storage->address != origin.base)
            throw robix::DiagnosticFailure(error("Pointer004", "Pointer storage lifetime has ended", origin.owner));
    }

    Value allocationPointer(const Allocation& allocation, uint64_t extent) {
        Value pointer{"Ptr", allocation.address};
        pointer.pointerOrigin = PointerOrigin{allocation.name, allocation.address, extent};
        return pointer;
    }

    void checkPointerExtent(const PointerOrigin& origin, uint64_t size) {
        if (size > origin.extent)
            throw robix::DiagnosticFailure(error("Pointer004", "Pointer access exceeds storage", origin.owner));
        const auto limit = origin.extent - size;
        if (!origin.offset.empty() && origin.offset.front() != '%') {
            if (std::stoull(origin.offset) <= limit) return;
            throw robix::DiagnosticFailure(error("Pointer004", "Pointer access exceeds storage", origin.owner));
        }
        trapUnless(emit("icmp ugt " + irType("USize") + " " + origin.offset + ", " + std::to_string(limit)), "address");
    }

    void checkPointerAccess(const Value& pointer, const std::string& element) {
        if (!pointer.pointerOrigin) return;
        const auto layout = fixedNativeStorage(element, false);
        if (!layout)
            throw robix::DiagnosticFailure(error("Pointer004", "Raw access needs a fixed-size pointee", element));
        checkPointerExtent(*pointer.pointerOrigin, layout->size);
    }

    uint64_t alignedPointerAccess(const Value& pointer, const std::string& element) {
        const auto layout = fixedNativeStorage(element, false);
        if (!layout)
            throw robix::DiagnosticFailure(error("Pointer004", "Aligned access needs a fixed-size pointee", element));
        if (layout->alignment > 1) {
            const auto native = irType("USize");
            const auto address = emit("ptrtoint " + irType(pointer.type) + " " + pointer.operand + " to " + native);
            const auto lowBits = emit("and " + native + " " + address + ", " + std::to_string(layout->alignment - 1));
            trapUnless(emit("icmp ne " + native + " " + lowBits + ", 0"), "alignment");
        }
        return layout->alignment;
    }

    Value rawPointer(bool offset = false) {
        auto address = concreteValue(value("Ptr"));
        if (!rawPointerType(address.type) || nullableType(address.type)) {
            auto issue = error(offset ? "Pointer001" : "Pointer002", "Invalid raw address",
                "expected Ptr or a non-null typed pointer, found " + address.type);
            issue.suggestion = "Check nullable pointers for presence before using them.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (pointerAddressSpace(address.type)) requireHardware("address-space access");
        checkPointerLifetime(address);
        return address;
    }

    [[noreturn]] void invalidPointerArithmetic(const std::string& operation, const robix::SourceSpan& site) const {
        auto issue = error("Pointer001", "Invalid pointer arithmetic", "operator '" + operation + "' cannot be used on a raw pointer");
        issue.span = site;
        issue.suggestion = "Use Offset(pointer, displacement) in an Unsafe boundary with a Ptr and an ISize byte displacement.";
        throw robix::DiagnosticFailure(std::move(issue));
    }

    Value offsetDistance() {
        try {
            return typedValue("ISize");
        } catch (robix::DiagnosticFailure& failure) {
            if (failure.detail.code == "Type001" && failure.detail.expected == "ISize") {
                failure.detail.code = "Pointer001";
                failure.detail.title = "Invalid Offset argument";
                failure.detail.suggestion = "Provide an ISize displacement in bytes.";
            }
            throw;
        }
    }

    Value rawExpression(std::string operation) {
        expect(operation);
        expect("(");
        if (operation == "Utf8CString" || operation == "Utf16CString") return foreignString(operation);
        const bool load = operation == "Load" || operation == "LoadAligned" || operation == "LoadUnaligned";
        if (load || operation == "DeviceLoad" || operation == "CallNative")
            instructions += "  ; robix.native.unsynchronized\n";
        const auto native = irType("USize");
        if (operation == "Address") {
            const auto& storage = liveAllocation(identifier());
            expect(")");
            return allocationPointer(storage, 4);
        }
        if (operation == "PointerTo") {
            auto address = typedValue("Ptr");
            checkPointerLifetime(address);
            expect(",");
            const auto element = type();
            const auto space = optionalAddressSpace();
            const auto target = pointerType(element, space);
            expect(")");
            if (space) {
                requireHardware("address-space conversion");
                address.operand = emit("addrspacecast ptr " + address.operand + " to " + irType(target));
            }
            address.type = target;
            return address;
        }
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
            if (bits.operand == "0")
                throw robix::DiagnosticFailure(error("Pointer002", "Null address cannot form a Ptr",
                    "use Null in a nullable pointer type"));
            if (!literalOperand(bits))
                trapUnless(emit("icmp eq " + native + " " + bits.operand + ", 0"), "address");
            return {"Ptr", emit("inttoptr " + native + " " + bits.operand + " to ptr")};
        }
        if (operation == "BufferAddress") {
            const auto& storage = handle(identifier(), "buffer");
            expect(")");
            return allocationPointer(storage, static_cast<uint64_t>(storage.capacity) * 4);
        }
        if (operation == "FunctionAddress") {
            const auto name = referenceName(dottedName());
            std::string abi, convention;
            if (token == ",") {
                advance();
                abi = identifier();
                if (!nativeConvention(abi))
                    throw robix::DiagnosticFailure(error("Native003", "Unknown callback calling convention", abi));
                if (abi != "Cdecl") {
                    if (!abiTarget.empty())
                        throw robix::DiagnosticFailure(error("Native003", "Callback convention requires x86-64", abi));
#if defined(_M_X64) || defined(__x86_64__)
                    convention = abi == "Win64" ? "win64cc " : "x86_64_sysvcc ";
#else
                    throw robix::DiagnosticFailure(error("Native003", "Callback convention requires x86-64", abi));
#endif
                }
            }
            expect(")");
            const auto found = functions.find(name);
            if (found == functions.end() || overloads.count(name) || genericFunctions.count(name) || asyncFunctions.count(name) ||
                compileTimeOnlyFunctions.count(name) ||
                constantGenerics.count(name) || infixFunctions.count(name) ||
                !found->second.thrown.empty() || found->second.nativeVariadic ||
                found->second.parameters != std::vector<std::string>{"Int32"} ||
                found->second.result != "Int32")
                throw std::runtime_error("FunctionAddress requires a fixed Function(Int32): Int32");
            const auto target = symbol(name);
            if (external.count(name)) {
                const std::string native = usesWin64Convention("") ? "win64cc " :
                                           usesSysVConvention("") ? "x86_64_sysvcc " : "";
                const auto requested = convention.empty() ? native : convention;
                const auto actual = callingConventions.count(name) ? callingConventions.at(name) : native;
                if (actual != requested)
                    throw robix::DiagnosticFailure(error("Native003", "Incompatible native function address",
                        "FunctionAddress requires a matching default or explicit ABI"));
                return {"Ptr", "@" + target};
            }
            const auto adapter = "robix.callback." + target + (convention.empty() ? "" : "." + abi);
            if (convention.empty()) defaultCallbackAdapters.insert("@" + adapter);
            if (nativeCallbackAdapters.insert(adapter).second)
                definitions += "define internal " + convention + "i32 @" + adapter + "(i32 %argument) nounwind {\n"
                               "  %result = call i32 @" + target + "(i32 %argument)\n"
                               "  ret i32 %result\n}\n";
            return {"Ptr", "@" + adapter};
        }
        auto pointer = rawPointer(operation == "Offset");
        const auto& address = pointer.operand;
        const auto element = pointerElement(pointer.type);
        const auto addressType = irType(pointer.type);
        if (load) {
            expect(")");
            checkPointerAccess(pointer, element);
            const auto alignment = operation == "LoadAligned" ? alignedPointerAccess(pointer, element) : 1;
            return loadValue(element, address, alignment, robix::ir::Access::Volatile, addressType);
        }
        if (operation == "Offset") {
            expect(",");
            const auto offset = offsetDistance();
            expect(")");
            if (pointer.pointerOrigin) {
                auto& origin = *pointer.pointerOrigin;
                if (origin.offset.front() != '%' && literalOperand(offset)) {
                    const auto previous = std::stoll(origin.offset);
                    const auto delta = std::stoll(offset.operand);
                    if (delta < -previous || delta > static_cast<int64_t>(origin.extent) - previous)
                        throw robix::DiagnosticFailure(error("Pointer004", "Pointer offset exceeds storage", origin.owner));
                    origin.offset = std::to_string(previous + delta);
                } else {
                    origin.offset = emit("add " + native + " " + origin.offset + ", " + offset.operand);
                    checkPointerExtent(origin, 0);
                }
            }
            pointer.operand = emit("getelementptr i8, " + addressType + " " + address + ", " + native + " " + offset.operand);
            return pointer;
        }
        if (operation == "AddressOf") {
            expect(")");
            return {"USize", emit("ptrtoint " + addressType + " " + address + " to " + native)};
        }
        if (operation == "CallNative") {
            if (pointer.type != "Ptr") throw robix::DiagnosticFailure(error("Pointer002", "Invalid native function address", "expected opaque Ptr"));
            expect(",");
            const auto value = typedValue("Int32");
            expect(")");
            return {"Int32", emit("call i32 " + address + "(i32 " + value.operand + ")")};
        }
        requireHardware(operation);
        if (pointerAddressSpace(pointer.type))
            throw robix::DiagnosticFailure(error("Pointer003", "Invalid device or atomic address space", "this operation requires address space 0"));
        checkPointerAccess(pointer, element);
        if (operation == "DeviceLoad") {
            if (element != "Int32")
                throw robix::DiagnosticFailure(error("Pointer002", "Invalid device address", "the operation requires an Int32 pointee"));
            expect(")");
            return loadValue(element, address, 1, robix::ir::Access::Volatile);
        }
        const auto alignment = atomicAccess(pointer, element);
        const auto type = irType(element);
        if (operation == "AtomicLoad") {
            const auto ordering = atomicOrdering(operation);
            expect(")");
            return {element, emit("load atomic " + type + ", ptr " + address + " " + ordering + alignment)};
        }
        expect(",");
        const auto first = typedValue(element);
        if (operation == "AtomicCompareExchange") {
            expect(",");
            const auto desired = typedValue(element);
            const auto [success, failure] = compareExchangeOrders();
            expect(")");
            const auto exchanged = emit("cmpxchg ptr " + address + ", " + type + " " + first.operand +
                                         ", " + type + " " + desired.operand + " " + success + " " + failure + alignment);
            return {"Bool", emit("extractvalue { " + type + ", i1 } " + exchanged + ", 1")};
        }
        static const std::map<std::string, std::string> updates = {{"AtomicExchange", "xchg"},
            {"AtomicAdd", "add"}, {"AtomicSubtract", "sub"}, {"AtomicAnd", "and"},
            {"AtomicOr", "or"}, {"AtomicXor", "xor"}};
        const auto ordering = atomicOrdering(operation);
        expect(")");
        return {element, emit("atomicrmw " + updates.at(operation) + " ptr " + address + ", " + type + " " +
                              first.operand + " " + ordering + alignment)};
    }

    void rawStatement(std::string operation) {
        expect(operation); expect("(");
        const bool store = operation == "Store" || operation == "StoreAligned" || operation == "StoreUnaligned";
        if (store || operation == "DeviceStore")
            instructions += "  ; robix.native.unsynchronized\n";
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
            const auto ordering = atomicOrdering(operation);
            expect(")");
            requireHardware(operation);
            instructions += "  ; robix.native.atomic\n  fence " + ordering + "\n";
            return;
        }
        const auto pointer = rawPointer();
        const auto& address = pointer.operand;
        const auto element = pointerElement(pointer.type);
        checkPointerAccess(pointer, element);
        if (!store && pointerAddressSpace(pointer.type))
            throw robix::DiagnosticFailure(error("Pointer003", "Invalid device or atomic address space", "this operation requires address space 0"));
        if (operation == "DeviceStore" && element != "Int32")
            throw robix::DiagnosticFailure(error("Pointer002", "Invalid device address", "the operation requires an Int32 pointee"));
        expect(",");
        const auto data = typedValue(element).operand;
        if (!store) requireHardware(operation);
        if (operation == "AtomicStore") {
            const auto ordering = atomicOrdering(operation);
            expect(")");
            const auto alignment = atomicAccess(pointer, element);
            instructions += "  store atomic " + irType(element) + " " + data + ", ptr " + address + " " +
                            ordering + alignment + "\n";
        } else {
            expect(")");
            const auto alignment = operation == "StoreAligned" ? alignedPointerAccess(pointer, element) : 1;
            storeValue({element, data}, address, alignment, robix::ir::Access::Volatile, irType(pointer.type));
        }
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

    Value unsafeCall(bool statement) {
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
        const auto outerUnsafeBlock = std::exchange(insideUnsafeBlock, false);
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
        insideUnsafeBlock = outerUnsafeBlock;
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

    const char* foreignExtension(const std::string& type, const std::string& convention) const {
        if (arm64AbiTarget()) return "";
        if (type == "Bool" && ROBIX_C_BOOL_ZERO_EXTEND) return "zeroext";
#if !defined(_WIN32)
        const bool sysv = ROBIX_C_BOOL_ZERO_EXTEND && convention != "win64cc ";
#else
        const bool sysv = convention == "x86_64_sysvcc ";
#endif
        if (sysv && (type == "Int8" || type == "Int16")) return "signext";
        if (sysv && (type == "UInt8" || type == "UInt16")) return "zeroext";
        return "";
    }

    std::pair<std::string, std::string> activateScopedCallback(Value& callback) {
        if (!defaultCallbackAdapters.count(callback.operand))
            throw robix::DiagnosticFailure(error("Native008", "Invalid scoped callback",
                "pass FunctionAddress of a fixed non-throwing Robix function with the default C convention directly"));
        const auto adapter = "@robix.scoped." + callback.operand.substr(1);
        const auto active = adapter + ".active";
        if (scopedCallbackAdapters.insert(adapter).second)
            definitions += active + " = internal thread_local global i1 false\n"
                           "define internal i32 " + adapter + "(i32 %argument) nounwind {\n"
                           "  %available = load i1, ptr " + active + "\n"
                           "  br i1 %available, label %invoke, label %rejected\n"
                           "invoke:\n"
                           "  %result = call i32 " + callback.operand + "(i32 %argument)\n"
                           "  ret i32 %result\n"
                           "rejected:\n"
                           "  ret i32 -1\n}\n";
        callback.operand = adapter;
        const auto prior = emit("load i1, ptr " + active);
        instructions += "  store i1 true, ptr " + active + "\n";
        return {active, prior};
    }

    static bool foreignScalar(const std::string& type) {
        return integerWidth(type) || floatType(type) || type == "Bool" ||
               (rawPointerType(type) && pointerAddressSpace(type) == 0);
    }

    static uint64_t alignCStorage(uint64_t offset, uint64_t alignment) {
        if (offset > UINT64_MAX - (alignment - 1))
            throw std::runtime_error("C aggregate size overflows");
        return (offset + alignment - 1) & ~(alignment - 1);
    }

    std::optional<NativeStorage> x64CStorage(const std::string& type) {
        return fixedNativeStorage(type, true);
    }

    std::optional<NativeStorage> fixedNativeStorage(const std::string& type, bool foreign,
                                                   std::vector<uint64_t>* offsets = nullptr) {
        if (foreignScalar(type) || (!foreign && (type == "Char" || rawPointerType(type) ||
            textType(type) || exitCodeType(type) || type == "$OwnedCell"))) {
            const auto bytes = type == "$OwnedCell" ? uint64_t{ROBIX_TARGET_POINTER_BITS / 8} : packedFieldSize(type);
            return NativeStorage{bytes, bytes};
        }
        NativeStorage layout{0, 1};
        const auto append = [&](NativeStorage field, bool packed = false, bool recordOffset = false) {
            const auto alignment = packed ? uint64_t{1} : field.alignment;
            layout.size = alignCStorage(layout.size, alignment);
            if (field.size > UINT64_MAX - layout.size)
                throw robix::DiagnosticFailure(error("Layout004", "Storage layout size overflows", type));
            if (recordOffset && offsets) offsets->push_back(layout.size);
            layout.size += field.size;
            layout.alignment = std::max(layout.alignment, alignment);
        };
        const auto arrayStorage = [&](const std::string& elementType, uint64_t count) -> std::optional<NativeStorage> {
            const auto element = fixedNativeStorage(elementType, foreign);
            if (!element || (foreign && !element->size)) return std::nullopt;
            if (element->size && count > UINT64_MAX / element->size)
                throw robix::DiagnosticFailure(error("Layout004", "Array layout size overflows", type));
            return NativeStorage{element->size * count, element->alignment};
        };
        if (const auto array = arrayTypes.find(type); array != arrayTypes.end()) {
            if (foreign && type.rfind("$Array$", 0) != 0) return std::nullopt;
            return arrayStorage(array->second.first, array->second.second);
        }
        if (const auto record = classes.find(type); record != classes.end()) {
            const auto& cls = record->second;
            if ((foreign && (!cls.structure || cls.fields.empty())) || !cls.virtualRoot.empty()) return std::nullopt;
            for (const auto& field : cls.fields) {
                if (foreign && !field.ownership.empty()) return std::nullopt;
                const auto storage = field.padding ? std::optional<NativeStorage>{{packedFieldSize(field.type), 1}} :
                                                    fixedNativeStorage(field.type, foreign);
                if (!storage) return std::nullopt;
                append(*storage, cls.packed, true);
            }
            if (!cls.structure) append({8, 8});
        } else if (foreign) {
            return std::nullopt;
        } else if (const auto overlay = nativeUnions.find(type); overlay != nativeUnions.end()) {
            return overlay->second.storage;
        } else if (const auto enumeration = enums.find(type); enumeration != enums.end()) {
            return fixedNativeStorage(enumeration->second.underlying, false);
        } else if (nullableType(type)) {
            const auto element = type.substr(0, type.size() - 1);
            const auto storage = fixedNativeStorage(element, false);
            if (!storage || nullableAddress(element)) return storage;
            append({1, 1});
            append(*storage);
        } else if (const auto map = mapTypes.find(type); map != mapTypes.end()) {
            const auto keys = arrayStorage(map->second.key, map->second.count);
            const auto values = arrayStorage(map->second.element, map->second.count);
            if (!keys || !values) return std::nullopt;
            append(*keys);
            append(*values);
        } else if (const auto sum = unionVariants.find(type); sum != unionVariants.end()) {
            append({4, 4});
            for (const auto& payload : sum->second.payloads) {
                const auto storage = fixedNativeStorage(payload, false);
                if (!storage) return std::nullopt;
                append(*storage);
            }
        } else if (type == "$Unary") {
            append({ROBIX_TARGET_POINTER_BITS / 8, ROBIX_TARGET_POINTER_BITS / 8});
            append({4, 4});
        } else {
            return std::nullopt;
        }
        layout.size = alignCStorage(layout.size, layout.alignment);
        return layout;
    }

    bool usesWin64Convention(const std::string& convention) const {
        if (!abiTarget.empty()) return false;
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
        return convention.empty() || convention == "win64cc ";
#else
        return convention == "win64cc ";
#endif
    }

    std::string win64Aggregate(const std::string& type, const std::string& convention) {
        if (!usesWin64Convention(convention)) return {};
        if (!classes.count(type)) return {};
        const auto storage = x64CStorage(type);
        if (!storage || !storage->size) return {};
        const auto size = storage->size;
        return size <= 8 && (size & (size - 1)) == 0 ? "i" + std::to_string(size * 8) : "ptr";
    }

    std::string foreignResultPointer(const std::string& type, const std::string& address, const std::string& arguments) {
        return "ptr sret(" + irType(type) + ") align 16 " + address + (arguments.empty() ? "" : ", " + arguments);
    }

    bool usesSysVConvention(const std::string& convention) const {
        if (abiTarget == "BareMetalX64") return convention.empty() || convention == "x86_64_sysvcc ";
        if (!abiTarget.empty()) return false;
#if !defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
        return convention.empty() || convention == "x86_64_sysvcc ";
#else
        return convention == "x86_64_sysvcc ";
#endif
    }

    bool usesWindowsArm64Convention(const std::string& convention) const {
        if (!convention.empty()) return false;
        if (!abiTarget.empty()) return abiTarget == "WindowsARM64";
#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
        return true;
#else
        return false;
#endif
    }

    bool usesLinuxArm64Convention(const std::string& convention) const {
        if (!convention.empty()) return false;
        if (!abiTarget.empty()) return abiTarget == "LinuxARM64" || abiTarget == "BareMetalARM64";
#if defined(__linux__) && defined(__aarch64__)
        return true;
#else
        return false;
#endif
    }

    struct FloatingMembers { std::string type; unsigned count = 0; };

    std::optional<FloatingMembers> arm64FloatingMembers(const std::string& type) {
        if (floatType(type)) return FloatingMembers{type, 1};
        if (const auto array = arrayTypes.find(type); array != arrayTypes.end()) {
            if (type.rfind("$Array$", 0) != 0 || !array->second.second) return std::nullopt;
            auto element = arm64FloatingMembers(array->second.first);
            if (!element || array->second.second > 4 / element->count) return std::nullopt;
            element->count *= static_cast<unsigned>(array->second.second);
            return element;
        }
        const auto record = classes.find(type);
        if (record == classes.end() || !record->second.structure || record->second.fields.empty()) return std::nullopt;
        FloatingMembers result;
        for (const auto& field : record->second.fields) {
            const auto members = arm64FloatingMembers(field.type);
            if (!members || result.count + members->count > 4 || (result.count && result.type != members->type))
                return std::nullopt;
            result.type = members->type;
            result.count += members->count;
        }
        return result;
    }

    std::string arm64AggregateParameter(const std::string& type, const std::string& convention) {
        const bool windows = usesWindowsArm64Convention(convention);
        if ((!windows && !usesLinuxArm64Convention(convention)) || !classes.count(type)) return {};
        if (const auto hfa = arm64FloatingMembers(type))
            return "[" + std::to_string(hfa->count) + " x " + irType(hfa->type) + "]";
        const auto storage = x64CStorage(type);
        if (!storage || !storage->size) return {};
        if (storage->size <= 8) return "i64";
        if (storage->size <= 16) return "[2 x i64]";
        return "ptr";
    }

    std::string arm64ParameterAttributes(const std::string& type, const std::string& convention) {
        return usesLinuxArm64Convention(convention) && classes.count(type) && arm64FloatingMembers(type)
            ? " alignstack(8)" : "";
    }

    std::string arm64AggregateResult(const std::string& type, const std::string& convention) {
        if ((!usesWindowsArm64Convention(convention) && !usesLinuxArm64Convention(convention)) ||
            !classes.count(type) || arm64FloatingMembers(type)) return {};
        const auto storage = x64CStorage(type);
        if (!storage || !storage->size) return {};
        if (storage->size <= 8) return "i" + std::to_string(storage->size * 8);
        if (storage->size <= 16) return "[2 x i64]";
        return "ptr";
    }

    enum class Eightbyte { Empty, Integer, Sse };
    struct SysVPart { std::string ir; uint64_t offset; Eightbyte kind; };
    struct SysVBanks { unsigned integer = 6, sse = 8; };
    struct SysVAggregate { bool memory = false; std::vector<SysVPart> parts; };

    bool classifySysVFields(const std::string& type, uint64_t offset, Eightbyte (&classes_)[2]) {
        const auto storage = x64CStorage(type);
        if (!storage || !storage->size || offset % storage->alignment) return false;
        if (foreignScalar(type)) {
            auto& part = classes_[offset / 8];
            if (!floatType(type)) part = Eightbyte::Integer;
            else if (part == Eightbyte::Empty) part = Eightbyte::Sse;
            return true;
        }
        if (const auto array = arrayTypes.find(type); array != arrayTypes.end()) {
            const auto& [element, count] = array->second;
            const auto stride = x64CStorage(element)->size;
            for (uint64_t i = 0; i < count; ++i)
                if (!classifySysVFields(element, offset + i * stride, classes_)) return false;
            return true;
        }
        const auto& record = classes.at(type);
        uint64_t fieldOffset = 0;
        for (const auto& field : record.fields) {
            if (field.padding) {
                fieldOffset += packedFieldSize(field.type);
                continue;
            }
            const auto fieldLayout = *x64CStorage(field.type);
            if (!record.packed) fieldOffset = alignCStorage(fieldOffset, fieldLayout.alignment);
            if (!classifySysVFields(field.type, offset + fieldOffset, classes_)) return false;
            fieldOffset += fieldLayout.size;
        }
        return true;
    }

    std::optional<SysVAggregate> sysvAggregate(const std::string& type, const std::string& convention) {
        if (!usesSysVConvention(convention) || !classes.count(type)) return std::nullopt;
        const auto storage = x64CStorage(type);
        if (!storage || !storage->size) return std::nullopt;
        Eightbyte kinds[2] = {};
        if (storage->size > 16 || !classifySysVFields(type, 0, kinds)) return SysVAggregate{true, {}};
        SysVAggregate result;
        for (uint64_t offset = 0; offset < storage->size; offset += 8) {
            const auto kind = kinds[offset / 8];
            const auto size = std::min<uint64_t>(8, storage->size - offset);
            if (kind == Eightbyte::Empty) continue;
            const auto ir = kind == Eightbyte::Integer ? "i" + std::to_string(size * 8) :
                            size <= 4 ? "float" : "double";
            result.parts.push_back({ir, offset, kind});
        }
        return result.parts.empty() ? std::nullopt : std::optional<SysVAggregate>{std::move(result)};
    }

    std::optional<SysVAggregate> sysvParameter(const std::string& type, const std::string& convention, SysVBanks& banks) {
        if (!usesSysVConvention(convention)) return std::nullopt;
        if (foreignScalar(type)) {
            auto& available = floatType(type) ? banks.sse : banks.integer;
            if (available) --available;
            return std::nullopt;
        }
        auto aggregate = sysvAggregate(type, convention);
        if (!aggregate || aggregate->memory) return aggregate;
        const auto integer = static_cast<unsigned>(std::count_if(aggregate->parts.begin(), aggregate->parts.end(),
            [](const SysVPart& part) { return part.kind == Eightbyte::Integer; }));
        const auto sse = static_cast<unsigned>(aggregate->parts.size()) - integer;
        if (integer > banks.integer || sse > banks.sse) return SysVAggregate{true, {}};
        banks.integer -= integer;
        banks.sse -= sse;
        return aggregate;
    }

    std::string sysvByValue(const std::string& type) {
        return "ptr byval(" + irType(type) + ") align 8 ";
    }

    static std::string sysvResultType(const SysVAggregate& aggregate) {
        if (aggregate.parts.size() == 1) return aggregate.parts.front().ir;
        return "{ " + aggregate.parts.front().ir + ", " + aggregate.parts.back().ir + " }";
    }

    std::string foreignParameters(const Signature& signature, const std::string& convention, bool sysvIndirect) {
        std::string arguments;
        SysVBanks banks;
        if (sysvIndirect) --banks.integer;
        for (size_t index = 0; index < signature.parameters.size(); ++index) {
            const auto& type = signature.parameters[index];
            const auto operand = "%arg." + signature.names[index];
            if (!arguments.empty()) arguments += ", ";
            const auto sysv = sysvParameter(type, convention, banks);
            if (sysv) {
                if (sysv->memory) arguments += sysvByValue(type) + operand;
                else for (size_t part = 0; part < sysv->parts.size(); ++part) {
                    if (part) arguments += ", ";
                    arguments += sysv->parts[part].ir + " " + operand + "." + std::to_string(part);
                }
            } else {
                auto carrier = win64Aggregate(type, convention);
                if (carrier.empty()) carrier = arm64AggregateParameter(type, convention);
                const std::string extension = foreignExtension(type, convention);
                arguments += (carrier.empty() ? irType(type) : carrier) +
                             arm64ParameterAttributes(type, convention) +
                             (extension.empty() ? " " : " " + extension + " ") + operand;
            }
        }
        if (signature.nativeVariadic) arguments += ", ...";
        return arguments;
    }

    std::vector<Value> readForeignVariadicArguments(const Signature& signature) {
        expect("(");
        std::vector<Value> arguments;
        for (const auto& type : signature.parameters) {
            if (!arguments.empty()) expect(",");
            arguments.push_back(typedValue(type));
        }
        while (token == ",") {
            advance();
            auto argument = concreteValue(value());
            if (argument.freshOwner || !foreignScalar(argument.type))
                throw robix::DiagnosticFailure(error("Native003", "Invalid C variadic argument",
                    "pass a C scalar or address-space-zero pointer"));
            if (argument.type == "Float32")
                argument = {"Float64", emit("fpext float " + argument.operand + " to double")};
            else if (argument.type == "Bool" || (integerWidth(argument.type) && integerWidth(argument.type) < 32)) {
                const std::string extend = argument.type.front() == 'I' ? "sext " : "zext ";
                argument = {"Int32", emit(extend + irType(argument.type) + " " + argument.operand + " to i32")};
            }
            arguments.push_back(std::move(argument));
        }
        expect(")");
        return arguments;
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
        const auto charge = uint64_t{64} + function.expression.size() + 32 * arguments.size();
        evaluationBudgets.push_back({name, function.steps, function.bytes});
        for (auto& budget : evaluationBudgets) {
            if (charge > budget.bytesLeft)
                throw robix::DiagnosticFailure(error("Binding005", "CompileTime working memory budget exceeded", budget.name));
            budget.bytesLeft -= charge;
        }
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
        evaluationBudgets.pop_back();
        for (auto& budget : evaluationBudgets) budget.bytesLeft += charge;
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
            if (formal == "$Channel") {
                const auto name = identifier();
                arguments[index++] = {"$Channel", handle(name, "channel").address};
            } else if (formal == "$OwnedCell") {
                if (conditionalExpressionDepth)
                    throw robix::DiagnosticFailure(error("Call001", "Conditional ownership transfer", "move the owner in an explicit statement scope"));
                arguments[index++] = moveCellInput();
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
        if (token == "Quote" && nextLexeme().kind == robix::TokenKind::OpenBrace) {
            requireLegacySyntax(token);
            throw robix::DiagnosticFailure(error("Pattern009", "Quote has no runtime value", "declare a Quote in a package expansion"));
        }
        if ((token == "Splice" || token == "Capture") && (quotedCaptures || (!functions.count(token) && !locals.count(token)))) {
            const bool external = token == "Capture";
            requireLegacySyntax(token);
            if (!quotedCaptures)
                throw robix::DiagnosticFailure(error("Pattern006", "Syntax capture requires a Quote expansion", token));
            advance(); expect("(");
            const auto name = identifier();
            expect(")");
            const auto capture = quotedCaptures->find(name);
            if (capture == quotedCaptures->end() || capture->second.size() != 1)
                throw robix::DiagnosticFailure(error("Pattern006", "Quote insertion requires exactly one captured value", name));
            const auto& bound = capture->second.front();
            if (external) {
                if (bound.externalName.empty() || bound.value.type.empty())
                    throw robix::DiagnosticFailure(error("Pattern008", "Explicit capture requires a scalar caller binding",
                        bound.externalName.empty() ? name : bound.externalName));
            } else if (!bound.externalName.empty()) {
                throw robix::DiagnosticFailure(error("Pattern006", "Splice requires a scalar capture", name));
            }
            return bound.value;
        }
        const auto literal = literalSyntax.find(locals.count(token) || allocation(token) ? std::string{} : syntaxKey(token));
        if (literal != literalSyntax.end())
            return expandSyntax(literal->first, token, [&] { advance(); return literal->second; });
        const auto pattern = grammarExpansions.find(locals.count(token) || allocation(token) || constantContext || constantBody ?
            std::string{} : syntaxKey(token));
        if (pattern != grammarExpansions.end())
            return expandSyntax(pattern->first, token, [&] { return expandGrammar(pattern->second, numericContext); });
        const auto extension = expressionSyntax.find(locals.count(token) || constantContext || constantBody ?
                                                    std::string{} : syntaxKey(token));
        if (extension != expressionSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { return primary(statement, numericContext); });

        if (insideUnsafeBlock && !constantContext && !constantBody && !locals.count(token) &&
            !functions.count(token) && rawExpressionName(token) && nextLexeme().kind == robix::TokenKind::OpenParenthesis)
            return rawExpression(token);

        const auto start = tokenStart, end = position;
        auto spelling = token;
        advance();
        if ((spelling == "EnvironmentValue" || spelling == "ReadStandardCharacter" || spelling == "WriteStandardText") &&
            token == "(" && !functions.count(spelling) && !locals.count(spelling)) {
            if (freestanding || constantContext || constantBody)
                throw robix::DiagnosticFailure(error("Startup001", "Hosted service is unavailable in this context", spelling));
            expect("(");
            if (spelling == "EnvironmentValue") {
                hostedServices |= Environment;
                const auto name = typedValue("String");
                expect(")");
                if (llvmIntrinsics.insert("@rx_RobixEnvironmentValue").second)
                    definitions += "declare ptr @rx_RobixEnvironmentValue(ptr)\n";
                return {"StringView?", emit("call ptr @rx_RobixEnvironmentValue(ptr " + name.operand + ")")};
            }
            if (spelling == "ReadStandardCharacter") {
                hostedServices |= StandardInput;
                expect(")");
                if (llvmIntrinsics.insert("@rx_RobixReadStandardCharacter").second)
                    definitions += "declare i32 @rx_RobixReadStandardCharacter()\n";
                return {"Int32", emit("call i32 @rx_RobixReadStandardCharacter()")};
            }
            hostedServices |= StandardOutput;
            const auto text = typedValue("String");
            expect(")");
            if (llvmIntrinsics.insert("@rx_RobixWriteStandardText").second)
                definitions += "declare i32 @rx_RobixWriteStandardText(ptr)\n";
            return {"Int32", emit("call i32 @rx_RobixWriteStandardText(ptr " + text.operand + ")")};
        }
        if ((spelling == "CommandArgumentCount" || spelling == "CommandArgumentAt") && !functions.count(spelling) && !locals.count(spelling)) {
            const auto site = sourceSpan();
            expect("(");
            const auto collection = identifier();
            const auto bound = locals.find(collection);
            if (bound == locals.end() || bound->second.type != "$EntryArguments")
                throw robix::DiagnosticFailure(error("Exit006", "Expected an entry-point argument collection", collection));
            const auto count = emit("extractvalue %robix.arguments " + bound->second.operand + ", 0");
            if (spelling == "CommandArgumentCount") {
                expect(")");
                return {"Int32", count};
            }
            expect(",");
            const auto index = typedValue("Int32");
            expect(")");
            trapUnless(emit("icmp uge i32 " + index.operand + ", " + count), "ArgumentBounds", site);
            const auto list = emit("extractvalue %robix.arguments " + bound->second.operand + ", 1");
            const auto address = emit("getelementptr ptr, ptr " + list + ", i32 " + index.operand);
            return loadValue("StringView", address);
        }
        if (spelling == "Mut" && token == "Ref") { spelling = "MutRef"; advance(); }
        if (readingTestSubject && spelling == "Main" && !locals.count(spelling)) spelling = "SubjectMain";
        if (!locals.count(spelling)) spelling = resolveTypeAlias(referenceName(std::move(spelling)));
        if (!(constantContext || constantBody) && token == "(" && rawExpressionName(spelling) &&
            !functions.count(spelling) && !locals.count(spelling))
            unsafeBoundaryRequired(spelling, robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
        if ((constantContext || constantBody) && spelling != "(" && spelling != "-" && spelling != "True" &&
            spelling != "False" && !constantScalar(spelling) && !constants.count(spelling) &&
            !constantFunctions.count(spelling) && !locals.count(spelling) &&
            !constantArithmeticName(spelling) && spelling != "SizeOf" && spelling != "AlignOf" && spelling != "OffsetOf" &&
            spelling != "AtomicIsLockFree" &&
            !(buildingClass && buildingClass->constants.count(spelling)) &&
            (spelling.empty() || (!rx_digit(spelling.front()) && spelling.front() != 39))) {
            auto issue = error("Binding004", "Invalid compile-time expression",
                               "use scalar literals, parameters, constants, or previously declared Const Function calls");
            issue.span = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (spelling == "Base" && token == "." && locals.count("This") && buildingClass && !buildingClass->base.empty()) {
            const auto& base = buildingClass->base;
            Value result{base, asBase(locals.at("This"), base)};
            result.baseDispatch = true;
            return result;
        }
        if (spelling == "This" && locals.count("This") && token != ".")
            throw robix::DiagnosticFailure(error("Interface001", "Invalid receiver use", "This must select an instance member"));
        if (spelling == "Function") return anonymousFunction();
        if ((spelling == "IteratorLength" || spelling == "IteratorNext" || spelling == "IteratorCurrent") &&
            token == "(" && !locals.count(spelling) && !functions.count(spelling)) {
            advance();
            const auto& iterator = handle(identifier(), "iterator");
            expect(")");
            const auto capacity = std::to_string(iterator.capacity);
            if (spelling == "IteratorLength") return {"Int32", capacity};
            const auto index = loadValue("Int32", iterator.cursor);
            if (spelling == "IteratorNext") {
                const auto advanced = emit("add i32 " + index.operand + ", 1");
                const auto hasItem = emit("icmp slt i32 " + advanced + ", " + capacity);
                const auto next = emit("select i1 " + hasItem + ", i32 " + advanced + ", i32 " + capacity);
                storeValue({"Int32", next}, iterator.cursor);
                if (!iterator.iteratorResult.empty()) {
                    const auto id = std::to_string(nextRegister++);
                    const auto map = "iteratorMap" + id, done = "iteratorReady" + id;
                    instructions.append(robix::ir::ConditionalBranch{hasItem, map, done});
                    instructions += map + ":\n";
                    std::string result;
                    if (iterator.generator.empty()) {
                        const auto item = loadValue("Int32", iteratorElement(iterator, {"Int32", next}));
                        const auto code = emit("extractvalue %callable " + iterator.iteratorMapper + ", 0");
                        const auto capture = emit("extractvalue %callable " + iterator.iteratorMapper + ", 1");
                        result = emit("call i32 " + code + "(i32 " + capture + ", i32 " + item.operand + ")");
                    } else {
                        const auto arguments = iterator.generatorArguments.empty() ? "" : ", " + iterator.generatorArguments;
                        result = emit("call " + irType(iterator.elementType) + " @" + iterator.generator + ".$generator(i32 " + next + arguments + ")");
                    }
                    storeValue({iterator.elementType, result}, iterator.iteratorResult);
                    instructions += "  br label %" + done + "\n" + done + ":\n";
                }
                return {"Bool", hasItem};
            }
            if (!iterator.iteratorResult.empty()) {
                trapUnless(emit("icmp uge i32 " + index.operand + ", " + capacity), "iteratorCurrent");
                return loadValue(iterator.elementType, iterator.iteratorResult);
            }
            return loadValue(iterator.elementType, iteratorElement(iterator, index));
        }
        if (spelling == "Set" && token == "{" && !locals.count(spelling) && !functions.count(spelling)) {
            advance();
            return arrayLiteral(numericContext, "$Set$", "}");
        }
        if (spelling == "SetContains" && token == "(" && !locals.count(spelling) && !functions.count(spelling)) return setContains();
        if (spelling == "Map" && token == "{" && !locals.count(spelling) && !functions.count(spelling)) return mapLiteral(numericContext);
        if (spelling == "MapGet" && token == "(" && !locals.count(spelling) && !functions.count(spelling)) return mapLookup();
        if (spelling == "Match" && token == "(" && !locals.count(spelling) && !functions.count(spelling)) {
            diagnoseLanguageSyntax(spelling, robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            return matchExpression(numericContext);
        }
        if (spelling == "Clone" && !locals.count(spelling) && !functions.count(spelling) && token == "(") {
            advance();
            auto original = concreteValue(value());
            expect(")");
            if (original.freshOwner || !original.borrowedFrom.empty() || !cloneableType(original.type))
                throw robix::DiagnosticFailure(error("Ownership004", "Value does not support cloning", original.type));
            return original;
        }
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
        if (spelling == "List" && !locals.count(spelling) && !functions.count(spelling) && !classes.count(spelling)) {
            if (token == "[") { advance(); return arrayLiteral(numericContext, "$List$"); }
            if (token == "<") spelling = arrayType("$List$");
        }
        if (const auto array = arrayTypes.find(spelling); array != arrayTypes.end()) {
            if (spelling.rfind("$Set$", 0) == 0)
                throw robix::DiagnosticFailure(error("Collection001", "Set constructor requires a literal", "use Set { ... }"));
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
        if (spelling == "Asm") {
            requireLegacySyntax(spelling);
            throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        }
        if (spelling == "Await") {
            const auto site = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            requireLanguageSyntax(*robix::syntaxRegistration(spelling), site);
            if (cleanupBody)
                throw robix::DiagnosticFailure(error("Async002", "Await is invalid in cleanup", "finish asynchronous work before leaving its scope"));
            return awaitTask(statement);
        }
        if (spelling == "DetachTask" && !functions.count(spelling) && !locals.count(spelling)) {
            const auto site = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
            requireLanguageSyntax(*robix::syntaxRegistration(spelling), site);
            auto issue = error("Async011", "Detached tasks are unavailable in the structured scheduler",
                "await or cancel the task in its declaring scope");
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (const auto unionType = unionVariants.find(spelling); unionType != unionVariants.end()) {
            expect(".");
            const auto label = identifier();
            const auto& variants = unionType->second.variants;
            const auto variant = std::find_if(variants.begin(), variants.end(), [&](const UnionVariant& item) { return item.name == label; });
            if (variant == variants.end())
                throw robix::DiagnosticFailure(error("Union001", "Unknown union variant", label));
            const auto layout = irType(spelling);
            std::string result = emit("insertvalue " + layout + " zeroinitializer, i32 " +
                                      std::to_string(std::distance(variants.begin(), variant)) + ", 0");
            if (!variant->payload.empty()) {
                expect("(");
                const auto payload = typedValue(variant->payload);
                expect(")");
                result = emit("insertvalue " + layout + " " + result + ", " + irType(payload.type) + " " +
                              payload.operand + ", " + std::to_string(variant->field));
            }
            return {spelling, result};
        }
        const auto enumeration = enums.find(spelling);
        if (enumeration != enums.end()) {
            expect(".");
            const auto name = identifier();
            const auto member = enumeration->second.members.find(name);
            if (member == enumeration->second.members.end())
                throw std::runtime_error("unknown enumeration member '" + spelling + "." + name + "'");
            return {spelling, member->second};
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
            std::string member;
            if (token == ".") { advance(); member = identifier(); }
            expect(")");
            const auto found = locals.find(name);
            if (found == locals.end() || found->second.type == "$T" || isLet(found->second) ||
                !found->second.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Borrow002", "Invalid reference origin", "reference requires a concrete local value"));
            const bool exclusive = spelling == "MutRef";
            if (exclusive && !member.empty() && hasClassInvariant(found->second.type))
                throw robix::DiagnosticFailure(error("Contract002", "Mutable field loan bypasses a class invariant", member));
            if (exclusive && !mutableSlots.count(name))
                throw std::runtime_error("MutRef requires a mutable local");
            checkBorrow(name, exclusive);
            auto element = found->second.type;
            std::string index;
            if (!member.empty()) {
                const auto* aggregate = receiverClass(element);
                if (!aggregate)
                    throw robix::DiagnosticFailure(error("Borrow002", "Invalid field reference", element));
                const auto field = std::find_if(aggregate->fields.begin(), aggregate->fields.end(),
                    [&](const Field& field) { return !field.padding && field.name == member; });
                if (field == aggregate->fields.end() || !field->ownership.empty() || (exclusive && !field->writable))
                    throw robix::DiagnosticFailure(error("Borrow002", "Invalid field reference", member));
                checkFieldAccess(element, *field);
                index = std::to_string(std::distance(aggregate->fields.begin(), field));
                element = field->type;
            }
            requireCopyableType(element);
            const auto layout = irType(found->second.type);
            auto slot = mutableSlots.count(name) ? mutableSlots.at(name) : reserveEntry(layout);
            if (!mutableSlots.count(name))
                instructions += "  store " + layout + " " + found->second.operand + ", ptr " + slot + "\n";
            if (!index.empty())
                slot = emit("getelementptr " + layout + ", ptr " + slot + ", i32 0, i32 " + index);
            Value reference{(exclusive ? "$MutRef:" : "$Ref:") + element, slot, name};
            reference.referencePlace = member;
            return reference;
        }
        if (spelling == "ReadRef") {
            expect("(");
            const auto reference = value();
            expect(")");
            const auto type = referenceType(reference);
            return loadValue(type, reference.operand, 1);
        }
        if (spelling == "AtomicIsLockFree") {
            expect("(");
            const auto element = type();
            expect(")");
            return {"Bool", atomicType(element) ? "1" : "0"};
        }
        if (spelling == "SizeOf" || spelling == "AlignOf" || spelling == "OffsetOf" || spelling == "ObjectStorageBytes") {
            expect("(");
            const bool accounting = spelling == "ObjectStorageBytes";
            const auto name = type(false, false, accounting);
            std::optional<size_t> fieldIndex;
            if (spelling == "OffsetOf") {
                expect(",");
                const auto field = identifier();
                if (const auto native = nativeUnions.find(name); native != nativeUnions.end()) {
                    if (!native->second.members.count(field))
                        throw robix::DiagnosticFailure(error("Union002", "Unknown native union field", field));
                    expect(")");
                    return {"USize", "0"};
                }
                if (!classes.count(name)) throw std::runtime_error("OffsetOf requires an aggregate type");
                const auto& fields = classes.at(name).fields;
                const auto found = std::find_if(fields.begin(), fields.end(), [&](const Field& item) {
                    return item.name == field;
                });
                if (found == fields.end()) throw std::runtime_error("unknown field in OffsetOf");
                checkFieldAccess(name, *found);
                fieldIndex = std::distance(fields.begin(), found);
            }
            expect(")");
            if (constantContext || constantBody) {
                std::vector<uint64_t> offsets;
                const auto storage = fixedNativeStorage(name, false, fieldIndex ? &offsets : nullptr);
                if (!storage)
                    throw robix::DiagnosticFailure(error("Binding004", "Nonconstant layout query",
                        name + " requires a runtime layout query"));
                const auto amount = fieldIndex ? offsets.at(*fieldIndex) :
                                    spelling == "AlignOf" ? storage->alignment : storage->size;
                return {"USize", std::to_string(amount)};
            }
            if (accounting && !classes.count(name))
                throw robix::DiagnosticFailure(error("Growth003", "Invalid object accounting type", "expected a class or struct"));
            const auto layout = irType(name);
            std::string offset;
            if (fieldIndex)
                offset = "getelementptr " + layout + ", ptr null, i32 0, i32 " + std::to_string(*fieldIndex);
            else if (spelling == "AlignOf")
                offset = "getelementptr { i8, " + layout + " }, ptr null, i32 0, i32 1";
            else
                offset = "getelementptr " + layout + ", ptr null, i32 1";
            const auto representation = irType("USize");
            auto bytes = emit("ptrtoint ptr " + emit(offset) + " to " + representation);
            if (accounting && classes.at(name).ownedBytes)
                bytes = emit("add " + representation + " " + bytes + ", " + std::to_string(classes.at(name).ownedBytes));
            return {"USize", bytes};
        }
        if (spelling == "ReadBits" || spelling == "WriteBits") {
            expect("(");
            const auto word = typedValue("UInt32");
            expect(",");
            const auto offset = typedValue("Int32");
            expect(",");
            const auto width = typedValue("Int32");
            auto position = [&](const Value& item) {
                uint32_t amount = 0;
                const auto end = item.operand.data() + item.operand.size();
                const auto parsed = std::from_chars(item.operand.data(), end, amount);
                if (parsed.ec != std::errc{} || parsed.ptr != end)
                    throw robix::DiagnosticFailure(error("Layout002", "Invalid bit field position",
                        "offset and width must be nonnegative constants"));
                return amount;
            };
            const auto start = position(offset), count = position(width);
            if (start >= 32 || !count || count > 32 - start)
                throw robix::DiagnosticFailure(error("Layout002", "Invalid bit field range", "bit field lies outside UInt32"));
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
            checkPointerLifetime(left);
            checkPointerLifetime(right);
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
            if (left.borrowedFrom == right.borrowedFrom && left.referencePlace == right.referencePlace)
                return {"Bool", "1"};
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
            if (subject.freshOwner || !copyableType(subject.type))
                throw robix::DiagnosticFailure(error("Ownership003", "Cannot copy an owner or loan",
                    "use an explicit ownership operation"));
            if (!structuralType(subject.type))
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
        if (spelling == "[") return arrayLiteral(numericContext);
        if (spelling == "PopOwned") {
            expect("(");
            const auto address = handle(identifier(), "owned stack").address;
            expect(")");
            declareMemoryService("@rx_mem_owned_pop", "ptr", "ptr");
            const auto cell = emit("call ptr @rx_mem_owned_pop(ptr " + address + ")");
            trapUnless(emit("icmp eq ptr " + cell + ", null"), "capacity");
            return {"$OwnedCell", cell, {}, true};
        }
        if (spelling == "GroupLiveBytes" || spelling == "GroupReservedBytes" || spelling == "GroupPeakLiveBytes" ||
            spelling == "GroupRetentionMark" || spelling == "GroupNetRetainedBytes") {
            expect("(");
            const auto binding = identifier();
            const auto* group = allocation(binding);
            if (!group || group->address.empty() || (group->kind != "group" && group->kind != "queue" && group->kind != "owned stack"))
                throw std::runtime_error("memory metrics require a live allocation group, queue, or owned stack");
            const auto address = group->address;
            const auto markType = "$Retention:" + address;
            const std::string prefix = group->kind == "owned stack" ? "@rx_mem_owned_" : "@rx_mem_group_";
            Value baseline;
            if (spelling == "GroupNetRetainedBytes") {
                expect(",");
                baseline = value();
                if (baseline.type != markType)
                    throw robix::DiagnosticFailure(error("Growth001", "Invalid collection retention mark",
                        "capture the baseline with GroupRetentionMark on the same collection"));
            }
            expect(")");
            const auto service = prefix + (spelling == "GroupPeakLiveBytes" ? "peak_live_bytes" :
                spelling == "GroupReservedBytes" ? "reserved_bytes" : "live_bytes");
            declareMemoryService(service, "i64", "ptr");
            const auto current = emit("call i64 " + service + "(ptr " + address + ")");
            if (spelling == "GroupNetRetainedBytes")
                return {"Int64", emit("sub i64 " + current + ", " + baseline.operand)};
            return {spelling == "GroupRetentionMark" ? markType : "UInt64", current};
        }
        if ((spelling == "ChannelSend" || spelling == "ChannelReceive") && !functions.count(spelling) && !locals.count(spelling)) {
            requireLanguageSyntax(*robix::syntaxRegistration(spelling),
                robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            expect("(");
            const auto channel = handle(identifier(), "channel").address;
            if (spelling == "ChannelSend") {
                expect(",");
                const auto item = typedValue("Int32");
                expect(")");
                return {"Bool", emit("call i1 @robix.channel.send(ptr " + channel + ", i32 " + item.operand + ")")};
            }
            expect(")");
            const auto result = emit("call i64 @robix.channel.receive(ptr " + channel + ")");
            const auto present = emit("icmp ne i64 " + result + ", 4294967296");
            const auto payload = emit("trunc i64 " + result + " to i32");
            const auto layout = irType("Int32?");
            const auto tagged = emit("insertvalue " + layout + " poison, i1 " + present + ", 0");
            return {"Int32?", emit("insertvalue " + layout + " " + tagged + ", i32 " + payload + ", 1")};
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
            requireUnsafeContext();
            expect("(");
            if (token == "Asm") {
                auto result = inlineAssembly(statement);
                expect(")");
                return result;
            }
            if (rawExpressionName(token)) {
                auto result = rawExpression(token);
                expect(")");
                return result;
            }
            if (external.count(token) || unsafeFunctions.count(token)) {
                auto result = unsafeCall(statement);
                expect(")");
                return result;
            }
            throw std::runtime_error("expected a supported Unsafe expression");
        }
        if (const auto local = locals.find(spelling); local != locals.end()) {
            if (local->second.type == "$EndedBorrow")
                throw robix::DiagnosticFailure(error("Borrow002", "Reference has ended", spelling));
            checkBorrow(spelling);
            if (nullableType(local->second.type) && !local->second.currentType.empty() &&
                token != "?." && token != "??" && numericContext != local->second.type)
                return optionalPayload(local->second);
            return mutableSlots.count(spelling) ? loadValue(local->second.type, mutableSlots.at(spelling)) : local->second;
        }
        auto constant = constants.find(spelling);
        if (constant != constants.end()) return constant->second;
        if (const auto boundary = linkerBoundaries.find(spelling); boundary != linkerBoundaries.end()) {
            if (constantContext || constantBody)
                throw robix::DiagnosticFailure(error("Layout001", "Linker address in a constant expression", spelling));
            return {"Ptr", "@" + boundary->second};
        }
        if (const auto data = nativeData.find(spelling); data != nativeData.end()) {
            if (constantContext || constantBody)
                throw robix::DiagnosticFailure(error("Layout001", "Native storage in a constant expression", spelling));
            markNativeDataAccess(data->second.kind);
            return loadValue(data->second.type, "@robix.data." + spelling);
        }
        if (const auto global = hostedGlobals.find(spelling); global != hostedGlobals.end()) {
            if (constantContext || constantBody)
                throw robix::DiagnosticFailure(error("Startup002", "Runtime global in constant expression", spelling));
            if (ownsStorage(global->second)) {
                const auto live = emit("load i1, ptr @robix.global.live." + spelling);
                trapUnless(emit("xor i1 " + live + ", true"), "GlobalLifetime");
            }
            return loadValue(global->second, "@robix.global." + spelling);
        }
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
            if (nativeOwnershipSinks.count(spelling))
                throw robix::DiagnosticFailure(error("Native004", "Ownership sink requires TransferToNative", spelling));
            if (asyncFunctions.count(spelling))
                throw robix::DiagnosticFailure(error("Async002", "Async function requires a task call", spelling));
            if (assemblyOwnership.count(spelling) && assemblyOwnership.at(spelling) != "NoOwnership")
                throw std::runtime_error("assembly ownership callback requires a tracked Allocator");
            const bool requiresUnsafe = external.count(spelling) && !threadSafeExternals.count(spelling) && !trustedBootstrap;
            if ((requiresUnsafe || allocatorCallbacks.count(spelling)) && !unsafeForeignCall && !insideUnsafeBlock)
                unsafeBoundaryRequired(spelling, robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            if (unsafeFunctions.count(spelling) && !unsafeForeignCall && !insideUnsafeBlock)
                throw robix::DiagnosticFailure(error("Unsafe001", "Unsafe function call requires Unsafe", spelling));
            // The boundary covers the named call, so nested argument expressions
            // must each declare any unsafe foreign call they contain.
            unsafeForeignCall = false;
            if (infixFunctions.count(spelling)) throw std::runtime_error("expected infix use of " + spelling);
            const auto& signature = fn->second;
            if (constantContext && constantFunctions.count(spelling)) {
                return evaluateConstant(spelling, readArguments(signature));
            }
            if (compileTimeOnlyFunctions.count(spelling) && !compileTimeOnlyFunctions.count(activeFunction))
                throw robix::DiagnosticFailure(error("Binding004", "CompileTime function requires constant evaluation", spelling));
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
            auto arguments = signature.nativeVariadic ? readForeignVariadicArguments(signature) :
                signature.variadic ? readVariadicArguments(signature) : readArguments(signature, generic ? &concrete : nullptr);
            if (generic) {
                if (concrete.empty() && functionTypeDefaults.count(spelling)) concrete = functionTypeDefaults.at(spelling);
                if (concrete.empty())
                    throw robix::DiagnosticFailure(error("Generic001", "Cannot infer type argument", "give an explicit type argument"));
                if (functionConstraints.count(spelling)) validateGeneric(functionConstraints.at(spelling), concrete);
            }
            std::string args = constantArgument;
            const auto convention = callingConventions.count(spelling) ? callingConventions.at(spelling) : "";
            const bool foreign = external.count(spelling);
            const bool borrowed = borrowedExternals.count(spelling);
            const bool scopedCallback = scopedCallbackExternals.count(spelling);
            std::pair<std::string, std::string> callbackActivation;
            if (scopedCallback) callbackActivation = activateScopedCallback(arguments.front());
            const auto sysvResult = foreign ? sysvAggregate(signature.result, convention) : std::nullopt;
            SysVBanks banks;
            if (sysvResult && sysvResult->memory) --banks.integer;
            for (size_t i = 0; i < signature.parameters.size(); ++i) {
                if (!args.empty()) args += ", ";
                const auto& formal = signature.parameters[i];
                auto& arg = arguments[i];
                if (formal == "$T" && concrete != "$T") {
                    auto slot = reserveEntry(irType(concrete));
                    instructions += "  store " + irType(concrete) + " " + arg.operand + ", ptr " + slot + "\n";
                    arg.operand = slot;
                }
                const std::string extension = foreign ? foreignExtension(formal, convention) : "";
                auto aggregate = foreign ? win64Aggregate(formal, convention) : "";
                if (foreign && aggregate.empty()) aggregate = arm64AggregateParameter(formal, convention);
                const auto sysv = foreign ? sysvParameter(formal, convention, banks) : std::nullopt;
                if (sysv) {
                    const auto slot = reserveEntry(sysv->memory ? irType(formal) : "[2 x i64]", 16);
                    if (!sysv->memory)
                        instructions += "  store [2 x i64] zeroinitializer, ptr " + slot + ", align 16\n";
                    storeValue(arg, slot, 16);
                    if (sysv->memory) args += sysvByValue(formal) + slot;
                    else for (size_t part = 0; part < sysv->parts.size(); ++part) {
                        if (part) args += ", ";
                        const auto& piece = sysv->parts[part];
                        const auto address = piece.offset ? emit("getelementptr i8, ptr " + slot + ", i32 8") : slot;
                        args += piece.ir + " " + emit("load " + piece.ir + ", ptr " + address + ", align 8");
                    }
                } else if (aggregate.empty()) {
                    const bool noEscape = borrowed && rawPointerType(formal);
                    if (noEscape) checkPointerLifetime(arg);
                    args += irType(formal) + (noEscape ? " nocapture" : "") +
                            (extension.empty() ? " " : " " + extension + " ") + arg.operand;
                } else {
                    const auto slot = reserveEntry(aggregate == "ptr" ? irType(formal) : aggregate, 16);
                    if (aggregate != "ptr")
                        instructions += "  store " + aggregate + " zeroinitializer, ptr " + slot + ", align 16\n";
                    storeValue(arg, slot, 16);
                    const auto operand = aggregate == "ptr" ? slot : emit("load " + aggregate + ", ptr " + slot + ", align 16");
                    args += aggregate + arm64ParameterAttributes(formal, convention) + " " + operand;
                }
            }
            std::string variadicType;
            if (signature.nativeVariadic) {
                variadicType = " (";
                for (const auto& parameter : signature.parameters) variadicType += irType(parameter) + ", ";
                variadicType += "...)";
                for (size_t i = signature.parameters.size(); i < arguments.size(); ++i)
                    args += ", " + irType(arguments[i].type) + " " + arguments[i].operand;
            }
            for (const auto& arg : arguments)
                if (arg.type == "$OwnedCell") commitCellMove(arg, spelling);
            if (external.count(spelling)) directForeignCalls.insert(spelling);
            if (!signature.thrown.empty()) {
                if (signature.result == "Void" && !statement)
                    throw std::runtime_error("Void call requires statement position");
                return checkedCall(spelling, signature, args,
                    robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset));
            }
            auto aggregate = foreign ? win64Aggregate(signature.result, convention) : "";
            if (foreign && aggregate.empty()) aggregate = arm64AggregateResult(signature.result, convention);
            if (sysvResult) {
                const auto slot = reserveEntry(sysvResult->memory ? irType(signature.result) : "[2 x i64]", 16);
                const auto target = " @" + symbol(spelling) + "(";
                if (sysvResult->memory) {
                    instructions += "  call " + convention + "void" + target +
                                    foreignResultPointer(signature.result, slot, args) + ")\n";
                } else {
                    const auto type = sysvResultType(*sysvResult);
                    const auto result = emit("call " + convention + type + target + args + ")");
                    for (size_t index = 0; index < sysvResult->parts.size(); ++index) {
                        const auto& part = sysvResult->parts[index];
                        const auto operand = sysvResult->parts.size() == 1 ? result :
                            emit("extractvalue " + type + " " + result + ", " + std::to_string(index));
                        const auto address = part.offset ? emit("getelementptr i8, ptr " + slot + ", i32 8") : slot;
                        instructions += "  store " + part.ir + " " + operand + ", ptr " + address + ", align 8\n";
                    }
                }
                return loadValue(signature.result, slot, 16);
            }
            if (!aggregate.empty()) {
                const auto slot = reserveEntry(aggregate == "ptr" ? irType(signature.result) : aggregate, 16);
                const auto target = " @" + symbol(spelling) + "(";
                if (aggregate == "ptr") {
                    instructions += "  call " + convention + "void" + target +
                                    foreignResultPointer(signature.result, slot, args) + ")\n";
                } else {
                    const auto bits = emit("call " + convention + aggregate + target + args + ")");
                    instructions += "  store " + aggregate + " " + bits + ", ptr " + slot + ", align 16\n";
                }
                return loadValue(signature.result, slot, 16);
            }
            const std::string extension = foreign ? foreignExtension(signature.result, convention) : "";
            const auto call = "call " + convention + (extension.empty() ? "" : extension + " ") +
                irType(signature.result) + variadicType + " @" + symbol(spelling) + "(" + args + ")";
            if (signature.result == "Void" || signature.result == "Never") {
                if (!statement) throw std::runtime_error(signature.result + " call requires statement position");
                instructions += "  " + call + "\n";
                if (signature.result == "Never") instructions += "  unreachable\n";
                return {signature.result, ""};
            }
            auto result = emit(call);
            if (scopedCallback)
                instructions += "  store i1 " + callbackActivation.second + ", ptr " + callbackActivation.first + "\n";
            if (signature.result == "$T" && concrete != "$T")
                return loadValue(concrete, result);
            return {signature.result, result, {}, signature.result == "$OwnedCell"};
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
                return {result, emit("call " + irType(result) + " @" + robix::nativeSymbol::member(method->second.owner, name) +
                                     "(" + methodOperands(arguments) + ")")};
            }
            if (cls->second.abstract)
                throw std::runtime_error("cannot construct abstract class '" + spelling + "'");
            const auto layout = irType(spelling);
            const bool implicitFields = cls->second.constructors.empty() && !cls->second.record;
            if (implicitFields) expect("(");
            auto object = constructorCall(spelling, cls->second);
            if (implicitFields) expect(")");
            if (!cls->second.structure) {
                if (!objectCounterDeclared) {
                    definitions += "@.object_counter = internal global i64 0, align 8\n";
                    objectCounterDeclared = true;
                }
                const auto id = emit("atomicrmw add ptr @.object_counter, i64 1 monotonic, align 8");
                object = emit("insertvalue " + layout + " " + object + ", i64 " + id + ", " +
                              std::to_string(cls->second.fields.size()));
                if (!cls->second.virtualRoot.empty())
                    object = emit("insertvalue " + layout + " " + object + ", " +
                                  virtualLayout(cls->second.virtualRoot) + " zeroinitializer, " +
                                  std::to_string(cls->second.fields.size() + 1));
            }
            Value constructed{spelling, object, {}, cls->second.destructor};
            if (hasClassInvariant(spelling)) {
                if (constructed.freshOwner) {
                    trackAllocation({"$construction", object, false,
                        "call void @" + spelling + ".$destructor(" + layout + " " + object + ")"}, spelling);
                }
                checkClassInvariants(constructed);
                if (constructed.freshOwner) {
                    unregisterCleanup(allocations.back());
                    allocations.pop_back();
                }
            }
            return constructed;
        }
        const auto site = robix::SourceSpan::at(sourcePath, source, start, end, sourceLineOffset, sourceColumnOffset);
        diagnoseLanguageSyntax(spelling == "[" ? "CollectionLiteral" : spelling, site);
        auto issue = error("Source001", "Unknown value", "unknown value '" + spelling + "'");
        issue.span = site;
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
        } else if (const auto sum = unionVariants.find(value.type); sum != unionVariants.end()) {
            field("UInt32", 0);
            for (size_t index = 0; index < sum->second.payloads.size(); ++index)
                field(sum->second.payloads[index], index + 1);
        } else {
            const auto& declarations = classes.at(value.type).fields;
            for (size_t index = 0; index < declarations.size(); ++index)
                if (!declarations[index].padding) field(declarations[index].type, index);
        }
        return fields;
    }

    bool structuralType(const std::string& type) const {
        const auto cls = classes.find(type);
        return arrayTypes.count(type) || unionVariants.count(type) || (cls != classes.end() && cls->second.structure);
    }

    std::string hashValue(const Value& subject) {
        if (subject.type.rfind("$Set$", 0) == 0) {
            std::string hash = "14695981039346656037";
            for (const auto& field : structuralFields(subject)) {
                const auto mixed = emit("mul i64 " + hashValue(field) + ", 1099511628211");
                hash = emit("xor i64 " + hash + ", " + mixed);
            }
            return hash;
        }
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
        if ((rawPointerType(subject.type) && subject.type != "Ptr") || exitCodeType(subject.type))
            return emit("ptrtoint " + irType(subject.type) + " " + subject.operand + " to i64");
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
        if (left.type.rfind("$Set$", 0) == 0) {
            const auto entries = structuralFields(right);
            std::string equal = "1";
            for (const auto& item : structuralFields(left))
                equal = emit("and i1 " + equal + ", " + setMembership(entries, item));
            return {"Bool", equal};
        }
        if (nullableType(left.type) && !rawPointerType(left.type)) {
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
            left.type != "Char" && (!rawPointerType(left.type) || left.type == "Ptr") && !enums.count(left.type))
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

    static std::string virtualLayout(const std::string& root) {
        return "%robix.virtual." + root;
    }

    static std::string virtualSnapshot(const std::string& type) {
        return "%robix.snapshot." + type;
    }

    std::string virtualFields(const Class& cls, const std::string& layout,
                              const std::string& operand, const std::string& output,
                              std::string value, size_t count) {
        for (size_t index = 0; index < count; ++index) {
            const auto offset = std::to_string(index);
            const auto field = emit("extractvalue " + layout + " " + operand + ", " + offset);
            value = emit("insertvalue " + output + " " + value + ", " +
                         irType(cls.fields[index].type) + " " + field + ", " + offset);
        }
        return value;
    }

    std::string asBase(const Value& receiver, const std::string& base, bool preserveVirtual = true) {
        if (receiver.type == base) return receiver.operand;
        const auto& target = classes.at(base);
        const auto layout = irType(base);
        const auto source = irType(receiver.type);
        auto value = virtualFields(target, source, receiver.operand, layout, "poison", target.fields.size());
        const auto identity = objectIdentity(receiver);
        value = emit("insertvalue " + layout + " " + value + ", i64 " + identity + ", " +
                     std::to_string(target.fields.size()));
        if (target.virtualRoot.empty()) return value;
        const auto stateType = virtualLayout(target.virtualRoot);
        std::string state = "zeroinitializer";
        if (preserveVirtual) {
            const auto& derived = *receiverClass(receiver.type);
            auto& snapshots = virtualSnapshots[target.virtualRoot];
            auto found = std::find(snapshots.begin(), snapshots.end(), receiver.type);
            const size_t slot = std::distance(snapshots.begin(), found) + 1;
            if (found == snapshots.end()) snapshots.push_back(receiver.type);
            const auto snapshot = virtualSnapshot(receiver.type);
            const auto payload = virtualFields(derived, source, receiver.operand, snapshot,
                                               "zeroinitializer", derived.fields.size());
            state = emit("extractvalue " + source + " " + receiver.operand + ", " +
                         std::to_string(derived.fields.size() + 1));
            const auto oldTag = emit("extractvalue " + stateType + " " + state + ", 0");
            const auto direct = emit("icmp eq i32 " + oldTag + ", 0");
            const auto tag = emit("select i1 " + direct + ", i32 " + std::to_string(slot) + ", i32 " + oldTag);
            state = emit("insertvalue " + stateType + " " + state + ", " + snapshot + " " + payload + ", " +
                         std::to_string(slot));
            state = emit("insertvalue " + stateType + " " + state + ", i32 " + tag + ", 0");
        }
        value = emit("insertvalue " + layout + " " + value + ", " + stateType + " " + state + ", " +
                     std::to_string(target.fields.size() + 1));
        return value;
    }

    Value callMember(const Value& receiver, const std::string& name, const Method& method,
                     const std::vector<Value>& arguments) {
        std::string owner = method.owner;
        std::string symbol = robix::nativeSymbol::member(owner, name);
        if (method.virtualMethod && !receiver.baseDispatch) {
            owner = receiver.type;
            virtualCalls.emplace(owner, name);
            if (owner != method.owner) {
                auto& snapshots = virtualSnapshots.at(receiverClass(owner)->virtualRoot);
                if (std::find(snapshots.begin(), snapshots.end(), owner) == snapshots.end())
                    snapshots.push_back(owner);
            }
            symbol = "robix.dispatch." + owner + "." + name;
        } else if (method.abstract) {
            throw std::runtime_error("cannot call abstract base member '" + name + "'");
        }
        const auto operand = asBase(receiver, owner);
        return {method.result, emit("call " + irType(method.result) + " @" + symbol + "(" +
            methodOperands(arguments, irType(owner) + " " + operand) + ")")};
    }

    void verifyVirtualStorage(const std::string& name, std::set<std::string>& active,
                              std::set<std::string>& checked) {
        if (checked.count(name)) return;
        if (!active.insert(name).second)
            throw robix::DiagnosticFailure(error("Class001", "Recursive polymorphic value layout",
                name + " embeds a value that needs the same virtual receiver storage"));
        const auto visit = [&](const std::string& type) { verifyVirtualStorage(type, active, checked); };
        if (const auto cls = classes.find(name); cls != classes.end()) {
            for (const auto& field : cls->second.fields) visit(field.type);
            if (!cls->second.virtualRoot.empty())
                for (const auto& candidate : virtualSnapshots.at(cls->second.virtualRoot))
                    for (const auto& field : classes.at(candidate).fields) visit(field.type);
        } else if (nullableType(name)) {
            visit(name.substr(0, name.size() - 1));
        } else if (const auto array = arrayTypes.find(name); array != arrayTypes.end()) {
            visit(array->second.first);
        } else if (const auto map = mapTypes.find(name); map != mapTypes.end()) {
            visit(map->second.key);
            visit(map->second.element);
        } else if (const auto variant = unionVariants.find(name); variant != unionVariants.end()) {
            for (const auto& item : variant->second.variants)
                if (!item.payload.empty()) visit(item.payload);
        }
        active.erase(name);
        checked.insert(name);
    }

    void emitVirtualDispatch() {
        std::set<std::string> active, checked, emittedSnapshots;
        std::string layouts;
        for (const auto& [root, snapshots] : virtualSnapshots) {
            verifyVirtualStorage(root, active, checked);
            std::string fields = "i32";
            for (const auto& name : snapshots) {
                const auto& cls = classes.at(name);
                if (cls.destructor)
                    throw robix::DiagnosticFailure(error("Conversion001", "Invalid owning virtual receiver",
                        "projecting " + name + " would copy storage owned by its destructor"));
                const auto layout = virtualSnapshot(name);
                fields += ", " + layout;
                if (!emittedSnapshots.insert(name).second) continue;
                std::string members;
                for (const auto& field : cls.fields) {
                    if (!members.empty()) members += ", ";
                    members += irType(field.type);
                }
                layouts += layout + " = type { " + members + " }\n";
            }
            layouts += virtualLayout(root) + " = type { " + fields + " }\n";
        }
        definitions.insert(0, layouts);
        for (const auto& call : virtualCalls) {
            const auto& type = call.first;
            const auto& member = call.second;
            const auto& cls = classes.at(type);
            const auto& method = cls.methods.at(member);
            const auto layout = irType(type);
            const auto stateType = virtualLayout(cls.virtualRoot);
            const auto result = irType(method.result);
            const auto& candidates = virtualSnapshots.at(cls.virtualRoot);
            std::vector<Value> args;
            for (const auto& parameter : method.signature.parameters)
                args.push_back({parameter, "%arg" + std::to_string(args.size())});
            const auto state = emit("extractvalue " + layout + " %self, " + std::to_string(cls.fields.size() + 1));
            const auto tag = emit("extractvalue " + stateType + " " + state + ", 0");
            instructions += "  switch i32 " + tag + ", label %direct [\n";
            std::vector<size_t> slots;
            for (size_t index = 0; index < candidates.size(); ++index) {
                if (!baseOf(type, candidates[index])) continue;
                slots.push_back(index);
                instructions += "    i32 " + std::to_string(index + 1) + ", label %case" + std::to_string(index) + "\n";
            }
            instructions += "  ]\ndirect:\n";
            const auto invoke = [&](const Method& impl, const std::string& object) {
                const auto value = emit("call " + result + " @" + impl.owner + "." + member + "(" +
                                        methodOperands(args, irType(impl.owner) + " " + object) + ")");
                instructions += "  ret " + result + " " + value + "\n";
            };
            if (method.abstract) instructions += "  unreachable\n";
            else invoke(method, asBase({type, "%self"}, method.owner));
            for (const auto index : slots) {
                const auto& candidate = candidates[index];
                const auto& impl = classes.at(candidate).methods.at(member);
                const auto& owner = classes.at(impl.owner);
                const auto ownerLayout = irType(impl.owner);
                instructions += "case" + std::to_string(index) + ":\n";
                const auto snapshot = emit("extractvalue " + stateType + " " + state + ", " + std::to_string(index + 1));
                auto object = virtualFields(owner, virtualSnapshot(candidate), snapshot, ownerLayout,
                                            "poison", owner.fields.size());
                object = virtualFields(owner, layout, "%self", ownerLayout, object,
                                       std::min(cls.fields.size(), owner.fields.size()));
                const auto identity = objectIdentity({type, "%self"});
                object = emit("insertvalue " + ownerLayout + " " + object + ", i64 " + identity + ", " +
                              std::to_string(owner.fields.size()));
                object = emit("insertvalue " + ownerLayout + " " + object + ", " + stateType + " " + state + ", " +
                              std::to_string(owner.fields.size() + 1));
                invoke(impl, object);
            }
            definitions += "define internal " + result + " @robix.dispatch." + type + "." + member + "(" +
                           methodOperands(args, layout + " %self") + ") {\n" + instructions.lower() + "}\n";
            instructions.clear();
        }
        for (const auto& [root, type] : virtualTypeTests) {
            definitions += "define internal i1 @robix.is." + root + "." + type +
                           "(i32 %tag) {\n  switch i32 %tag, label %no [\n";
            const auto& candidates = virtualSnapshots.at(root);
            for (size_t index = 0; index < candidates.size(); ++index) {
                const auto& candidate = candidates[index];
                if (candidate == type || baseOf(type, candidate) || classes.at(candidate).contracts.count(type))
                    definitions += "    i32 " + std::to_string(index + 1) + ", label %yes\n";
            }
            definitions += "  ]\nno:\n  ret i1 false\nyes:\n  ret i1 true\n}\n";
        }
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
        while (token == "." || token == "?." || token == "?" || token == "[" || (token == "(" &&
               (receiver.type == "$Unary" || classes.count(receiver.type) ||
                (isLet(receiver) && classes.count(receiver.currentType))))) {
            receiver = concreteValue(receiver, {}, false, true);
            if (receiver.freshOwner) throw std::runtime_error("bind the destructible receiver before accessing it");
            if (token == "?") {
                const auto site = sourceSpan();
                advance();
                const auto fn = functions.find(activeFunction);
                const auto result = classes.find(receiver.type);
                if (fn == functions.end() || result == classes.end() || !result->second.recoverableResult ||
                    result->second.fields.size() != 3 || constantContext || constantBody) {
                    auto issue = error("Result002", "Invalid postfix propagation",
                        "use a payload-bearing Recoverable Result in an ordinary Result-returning function");
                    issue.span = site;
                    if (nullableType(receiver.type))
                        issue.suggestion = "Use Require(value), ?. or ?? to access a nullable value.";
                    throw robix::DiagnosticFailure(std::move(issue));
                }
                propagateFailure(receiver, fn->second.result);
                receiver = {result->second.fields[1].type,
                            emit("extractvalue " + irType(receiver.type) + " " + receiver.operand + ", 1")};
                continue;
            }
            if (token == "?.") {
                if (contractPredicate)
                    throw robix::DiagnosticFailure(error("Contract001", "Conditional member selection is unavailable in a contract", "use a read-only predicate"));
                return safeMember(receiver, depth);
            }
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
                if (receiver.type.rfind("$Set$", 0) == 0)
                    throw robix::DiagnosticFailure(error("Collection001", "Set indexing is unavailable", "use SetContains to test membership"));
                const auto array = arrayTypes.find(receiver.type);
                if (array == arrayTypes.end()) {
                    const auto* cls = receiverClass(receiver.type);
                    if (!cls || !cls->methods.count("At"))
                        throw robix::DiagnosticFailure(error("Expression002", "Invalid index receiver", "indexing requires an Array or a suitable At method"));
                    const auto& method = cls->methods.at("At");
                    if (method.shared || method.property || method.signature.parameters != std::vector<std::string>{"Int32"})
                        throw robix::DiagnosticFailure(error("Expression002", "Invalid indexer signature", "At must accept one Int32 index"));
                    checkAccess(method.owner, method.access);
                    advance();
                    const auto index = typedValue("Int32");
                    expect("]");
                    receiver = callMember(receiver, "At", method, {index});
                    continue;
                }
                advance();
                const auto index = typedValue("Int32");
                expect("]");
                const auto& [element, length] = array->second;
                const auto layout = irType(receiver.type);
                checkArrayIndex(index, length);
                if (literalOperand(index)) {
                    receiver = {element, emit("extractvalue " + layout + " " + receiver.operand + ", " + index.operand)};
                } else {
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
            if (contractPredicate && (callable || token == "(" || interfaces.count(receiver.type) ||
                (classes.count(receiver.type) && classes.at(receiver.type).methods.count(name))))
                throw robix::DiagnosticFailure(error("Contract001", "Contract predicate cannot call a member", name));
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
            if (method == cls->methods.end() || method->second.shared)
                throw std::runtime_error("unknown method '" + receiver.type + "." + name + "'");
            const auto& declaration = method->second;
            checkAccess(declaration.owner, declaration.access);
            const auto arguments = declaration.property ? std::vector<Value>{} : readArguments(declaration.signature);
            receiver = callMember(receiver, name, declaration, arguments);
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
        const auto operatorStart = tokenStart, operatorEnd = position;
        advance();
        auto operand = concreteValue(unary(numericContext, depth + 1));
        if (rawPointerType(operand.type) && op != "!")
            invalidPointerArithmetic(op, robix::SourceSpan::at(sourcePath, source, operatorStart, operatorEnd,
                sourceLineOffset, sourceColumnOffset));
        if (operand.freshOwner) throw std::runtime_error("bind the destructible operand before using it");
        if (op == "!" && operand.type == "Bool")
            return {"Bool", literalOperand(operand) ? (operand.operand == "0" ? "1" : "0") :
                            emit("xor i1 " + operand.operand + ", 1")};
        if (op == "~" && flagEnum(operand.type))
            return {operand.type, emit("xor " + irType(operand.type) + " " + operand.operand + ", " +
                                       std::to_string(enums.at(operand.type).mask))};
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
        if (op == "Is") return testType(operand, target);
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
            const auto alias = operatorSyntax.find(key);
            if (alias != operatorSyntax.end()) op = alias->second;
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
            const auto operatorStart = tokenStart;
            if (op == "<<" || op == ">>") advance();
            const auto operatorSite = infix ? sourceSpan() : robix::SourceSpan{};
            auto readRight = [&] {
                advance();
                return value(numericContext, precedence + 1, withinComparison || comparisonOperator(op));
            };
            auto rhs = infix || alias != operatorSyntax.end() ?
                expandSyntax(key, op, readRight) : readRight();
            lhs.narrowedBinding.clear();
            lhs.narrowedType.clear();
            if (op == "+" && lhs.type == rhs.type && (lhs.type == "Ptr" || lhs.type == "String")) {
                const auto left = literalBytes.find(lhs.operand), right = literalBytes.find(rhs.operand);
                if (lhs.type == "String" && (left == literalBytes.end() || right == literalBytes.end()))
                    throw std::runtime_error("string concatenation requires compile-time string literals");
                if (left != literalBytes.end() && right != literalBytes.end()) {
                    lhs = stringConstant(left->second + right->second, lhs.type);
                    continue;
                }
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
            if ((rawPointerType(lhs.type) || rawPointerType(rhs.type)) && op != "==" && op != "!=")
                invalidPointerArithmetic(op, robix::SourceSpan::at(sourcePath, source, operatorStart,
                    operatorStart + op.size(), sourceLineOffset, sourceColumnOffset));
            if (op == "<" || op == ">" || op == "<=" || op == ">=") {
                lhs = orderComparison(op, lhs, rhs);
                continue;
            }
            if (op == "==" || op == "!=") {
                checkPointerLifetime(lhs);
                checkPointerLifetime(rhs);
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
            if (logical && lhs.type == rhs.type && flagEnum(lhs.type)) {
                lhs.operand = emit(std::string(opcode) + " " + irType(lhs.type) + " " + lhs.operand + ", " + rhs.operand);
                continue;
            }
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
        return robix::nativeSymbol::qualified(packageScope, leaf);
    }

    bool declaredPackageName(const std::string& name) const {
        return functions.count(name) || generators.count(name) || classes.count(name) || enums.count(name) || unionVariants.count(name) || interfaces.count(name) ||
               constants.count(name) || typeTemplates.count(name) || typeAliases.count(name) || overloads.count(name) || attributeClasses.count(name) ||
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
        if (readingSourceFile) return "<source:" + sourcePath + ">";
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
        const auto matches = [&](const std::string& name) {
            const auto found = functions.find(name);
            if (found == functions.end()) return false;
            if (result != "$RecoverableResult") return found->second.result == result;
            const auto type = classes.find(found->second.result);
            return type != classes.end() && type->second.recoverableResult;
        };
        if (packageScope.empty() && !packagePrefixes.count(token) && !importScope().aliases.count(token) &&
            !importScope().selected.count(token) && importScope().wildcards.empty())
            return matches(token);
        const auto first = token;
        const auto start = tokenStart, end = position;
        advance();
        const auto name = referenceName(first);
        token = first;
        tokenStart = start;
        position = end;
        return matches(name);
    }

    bool voidCallAtCursor() {
        return callAtCursor("Void");
    }

    enum class NativeLinkage { Default, Internal, Weak, Hidden };
    enum class LibraryHook { None, Init, Shutdown, Startup, HostedShutdown };

    std::string packageLinkage(bool privateDefinition = false) const {
        return privateDefinition || (!packageScope.empty() && owningPackage(packageScope) != standalonePackage)
            ? "internal " : "";
    }

    bool windowsAbiTarget() const {
        if (!abiTarget.empty()) return abiTarget == "WindowsARM64";
#ifdef _WIN32
        return true;
#else
        return false;
#endif
    }

    std::string functionLinkage(NativeLinkage linkage, const std::string& name) const {
        if (linkage == NativeLinkage::Internal || !packageLinkage(privateNames.count(name)).empty()) return "internal ";
        if (linkage == NativeLinkage::Weak) return "weak ";
        if (linkage == NativeLinkage::Hidden) return "hidden ";
        return "";
    }

    void emitCExport(const std::string& name, const std::string& exported, const Signature& signature) {
        const auto type = irType(signature.result);
        const std::string extension = foreignExtension(signature.result, "");
        std::string operands;
        for (size_t index = 0; index < signature.parameters.size(); ++index) {
            if (index) operands += ", ";
            operands += irType(signature.parameters[index]) + " %arg." + signature.names[index];
        }
        const std::string storage = windowsAbiTarget() ? "dllexport " : "";
        const std::string call = "call " + type + " @" + symbol(name) + "(" + operands + ")\n";
        definitions += "define " + storage + (extension.empty() ? "" : extension + " ") + type + " @" + exported +
                       "(" + foreignParameters(signature, "", false) + ") nounwind {\n";
        definitions += signature.result == "Void" ? "  " + call + "  ret void\n}\n" :
                       "  %result = " + call + "  ret " + type + " %result\n}\n";
    }

    void claimNativeSymbol(const std::string& name) {
        if (!nativeClaims.insert(name).second)
            throw robix::DiagnosticFailure(error("Native002", "Native symbol is already declared", name));
    }

    bool flagEnum(const std::string& type) const {
        const auto enumeration = enums.find(type);
        return enumeration != enums.end() && enumeration->second.flags;
    }

    std::string aggregateDefinition(const std::string& name, const Class& aggregate) {
        std::string layout;
        for (const auto& field : aggregate.fields) {
            if (!layout.empty()) layout += ", ";
            layout += irType(field.type);
        }
        if (!aggregate.structure) layout += layout.empty() ? "i64" : ", i64";
        if (!aggregate.virtualRoot.empty()) layout += ", " + virtualLayout(aggregate.virtualRoot);
        return irType(name) + (aggregate.packed ? " = type <{ " : " = type { ") +
               layout + (aggregate.packed ? " }>\n" : " }\n");
    }

    void recordDeclaration() {
        expect("Record");
        const auto name = declarationName(identifier());
        if (unavailable(name))
            throw robix::DiagnosticFailure(error("Record001", "Unavailable record name", name));
        Class record;
        record.structure = true;
        record.record = true;
        std::set<std::string> members;
        expect("(");
        while (token != ")") {
            const auto field = identifier();
            if (!members.insert(field).second)
                throw robix::DiagnosticFailure(error("Record001", "Duplicate record field", field));
            expect(":");
            const auto fieldType = type();
            record.fields.push_back({field, fieldType, {}, false, false, Access::Public, name});
            if (token == ")") break;
            expect(",");
            if (token == ")")
                throw robix::DiagnosticFailure(error("Record001", "Missing record field", "a comma must be followed by a field"));
        }
        expect(")");
        expect(";");
        definitions += aggregateDefinition(name, record);
        classes.emplace(name, std::move(record));
    }

    void unionDeclaration() {
        expect("Union");
        const auto name = declarationName(identifier());
        if (unavailable(name))
            throw robix::DiagnosticFailure(error("Union001", "Unavailable union name", name));
        expect("{");
        UnionType sum;
        std::string layout = "i32";
        std::set<std::string> labels;
        while (token != "}") {
            const auto label = identifier();
            if (!labels.insert(label).second)
                throw robix::DiagnosticFailure(error("Union001", "Duplicate union variant", label));
            UnionVariant variant{label, {}};
            if (token == "(") {
                advance();
                variant.payload = type();
                if (!constantScalar(variant.payload) && !enums.count(variant.payload))
                    throw robix::DiagnosticFailure(error("Union002", "Invalid union payload", "expected a scalar or enumeration type"));
                expect(")");
                const auto existing = std::find(sum.payloads.begin(), sum.payloads.end(), variant.payload);
                if (existing == sum.payloads.end()) {
                    sum.payloads.push_back(variant.payload);
                    variant.field = sum.payloads.size();
                    layout += ", " + irType(variant.payload);
                } else variant.field = 1 + static_cast<size_t>(std::distance(sum.payloads.begin(), existing));
            }
            sum.variants.push_back(std::move(variant));
            if (sum.variants.size() > 256)
                throw robix::DiagnosticFailure(error("Union001", "Too many union variants", name));
            expect(";");
        }
        expect("}");
        if (sum.variants.empty())
            throw robix::DiagnosticFailure(error("Union001", "A union requires at least one variant", name));
        unionVariants.emplace(name, std::move(sum));
        definitions += irType(name) + " = type { " + layout + " }\n";
    }

    void nativeUnionDeclaration() {
        expect("NativeUnion");
        const auto name = declarationName(identifier());
        if (unavailable(name))
            throw robix::DiagnosticFailure(error("Union001", "Unavailable native union name", name));
        expect("{");
        NativeUnion overlay{{0, 1}, {}};
        std::string anchor;
        uint64_t anchorSize = 0;
        while (token != "}") {
            expect("Var");
            const auto member = identifier();
            if (!overlay.members.insert(member).second)
                throw robix::DiagnosticFailure(error("Union001", "Duplicate native union field", member));
            expect(":");
            const auto field = type();
            const auto nested = nativeUnions.find(field);
            const auto layout = nested == nativeUnions.end() ? x64CStorage(field) : nested->second.storage;
            if (!layout || !layout->size)
                throw robix::DiagnosticFailure(error("Union002", "Invalid native union field", field));
            overlay.storage.size = std::max(overlay.storage.size, layout->size);
            if (anchor.empty() || layout->alignment > overlay.storage.alignment) {
                anchor = irType(field);
                anchorSize = layout->size;
                overlay.storage.alignment = layout->alignment;
            }
            expect(";");
        }
        expect("}");
        if (anchor.empty())
            throw robix::DiagnosticFailure(error("Union001", "Native union requires at least one field", name));
        overlay.storage.size = alignCStorage(overlay.storage.size, overlay.storage.alignment);
        const auto tail = overlay.storage.size - anchorSize;
        if (tail) anchor += ", [" + std::to_string(tail) + " x i8]";
        definitions += irType(name) + " = type { " + anchor + " }\n";
        nativeUnions.emplace(name, std::move(overlay));
    }

    void enumDeclaration(bool flags = false) {
        requireLegacySyntax("Enum");
        expect("Enum");
        const auto name = declarationName(identifier());
        if (unavailable(name)) throw std::runtime_error("unavailable enum name '" + name + "'");
        Enumeration enumeration;
        enumeration.flags = flags;
        if (flags) enumeration.underlying = "UInt32";
        if (token == ":") {
            advance();
            enumeration.underlying = type();
            if (!integerWidth(enumeration.underlying) || enumeration.underlying == "ISize" || enumeration.underlying == "USize")
                throw robix::DiagnosticFailure(error("Enum001", "Invalid enumeration representation", "expected a fixed-width integer type"));
        }
        if (flags && enumeration.underlying.front() != 'U')
            throw robix::DiagnosticFailure(error("Enum002", "Invalid flags representation", "expected an unsigned fixed-width integer type"));
        expect("{");
        const auto& underlying = enumeration.underlying;
        Value previous{underlying, ""};
        while (token != "}") {
            const auto member = identifier();
            Value initial{underlying, "0"};
            if (token == "=") {
                advance();
                const auto count = instructions.size();
                initial = typedValue(underlying);
                if (instructions.size() != count || !literalOperand(initial))
                    throw robix::DiagnosticFailure(error("Enum001", "Invalid enumeration member value", "expected a compile-time " + underlying));
            } else if (flags) {
                throw robix::DiagnosticFailure(error("Enum002", "Flag requires an explicit mask", member));
            } else if (!previous.operand.empty()) {
                try {
                    initial = constantIntegerArithmetic("+", previous, {underlying, "1"});
                } catch (const std::runtime_error&) {
                    throw robix::DiagnosticFailure(error("Enum001", "Enumeration value out of range", member + " exceeds " + underlying));
                }
            }
            if (!enumeration.members.emplace(member, initial.operand).second)
                throw robix::DiagnosticFailure(error("Enum001", "Duplicate enumeration member", member));
            if (flags) {
                const auto bits = integerBits(initial);
                if (bits && !(bits & (bits - 1))) enumeration.mask |= bits;
                else if (bits & ~enumeration.mask)
                    throw robix::DiagnosticFailure(error("Enum002", "Flag combination uses undeclared bits", member));
            }
            previous = std::move(initial);
            if (token == "}") break;
            expect(",");
        }
        expect("}");
        if (enumeration.members.empty()) throw std::runtime_error("enumeration requires at least one member");
        enums.emplace(name, std::move(enumeration));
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
        memberOwner = name;
        expect("(");
        std::string arguments;
        Signature signature;
        const auto overloadIndex = cls.constructors.size();
        if (constructor) {
            while (token != ")") {
                const auto parameter = identifier();
                expect(":");
                const auto parameterType = token == "Owned" ? ownedCellType() : type();
                const auto operand = "%arg." + parameter;
                if (locals.count(parameter) || allocation(parameter))
                    throw std::runtime_error("duplicate constructor parameter");
                if (parameterType == "$OwnedCell") trackAllocation({parameter, operand, false, {}});
                else locals.emplace(parameter, Value{parameterType, operand});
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
            for (auto item = allocations.rbegin(); item != allocations.rend(); ++item) {
                if (item->address.empty()) continue;
                if (item->kind == "constructionField") unregisterCleanup(*item);
                else releaseAllocation(*item);
            }
            endTrace();
            instructions += "  ret " + irType(name) + " " + result + "\n";
        } else {
            if (!statements("Void") && !terminateWithError()) returnStatement("Void");
        }
        expect("}");
        traceFrame.clear();
        allocations.clear();
        const auto native = constructor ? robix::nativeSymbol::constructor(name, overloadIndex) :
            robix::nativeSymbol::destructor(name, !cls.base.empty() && classes.at(cls.base).destructor);
        claimNativeSymbol(native);
        const auto body = "define internal " + (constructor ? irType(name) : "void") + " @" +
                          native + "(" + arguments +
                          ") {\n" + entryStorage + instructions.lower() + "}\n";
        memberOwner.clear();
        instructions.clear();
        entryStorage.clear();
        locals.clear();
        mutableSlots.clear();
        return body;
    }

    void classDeclaration(const std::string& instance = {}) {
        auto attributes = std::exchange(appliedAttributes, {});
        const auto start = tokenStart;
        const bool packed = token == "Packed";
        if (packed) advance();
        const bool abstract = token == "Abstract";
        const bool sealed = token == "Sealed";
        if (abstract || sealed) advance();
        if ((abstract || sealed) && (token == "Abstract" || token == "Sealed"))
            throw robix::DiagnosticFailure(error((abstract && token == "Abstract") || (sealed && token == "Sealed") ?
                "Modifier001" : "Modifier002", "Invalid aggregate modifiers", token));
        const bool structure = token == "Struct";
        if (packed && !structure) throw std::runtime_error("Packed requires Struct");
        if ((abstract || sealed) && token != "Class")
            throw std::runtime_error("Abstract and Sealed require Class");
        advance();
        const auto declared = identifier();
        const auto name = instance.empty() ? declarationName(declared) : instance;
        for (const auto& attribute : attributes) {
            if (attributeClasses.count(attribute.name) && token != "<") {
                checkAttributeTarget(attribute, structure ? "Struct" : "Class");
                retainAttributeMetadata(attribute, structure ? "Struct" : "Class", name);
                continue;
            }
            if (attribute.name != "MemoryBudget" || token == "<")
                throw robix::DiagnosticFailure(error("Attribute002", "Invalid attribute target", attribute.name + " requires a concrete declaration"));
            applyAttributeBudget(name, integerBits(attribute.arguments.front()), true);
        }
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
        cls.recoverableResult = structure && legacyPackage == "Recoverable" &&
            (declared == "Result" || declared == "ResultVoid");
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
                cls.virtualRoot = base.virtualRoot;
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
        ParserPosition invariant{};
        bool fieldsFinished = false;
        while (token != "}") {
            if (token == "Invariant") {
                requireLegacySyntax(token);
                if (cls.invariant || fieldsFinished)
                    throw robix::DiagnosticFailure(error("Contract002", "Invalid class invariant placement", "declare one invariant after fields and before methods"));
                cls.invariant = true;
                fieldsFinished = true;
                invariant = parserPosition();
                advance(); expect("(");
                size_t depth = 1;
                while (depth && !token.empty()) {
                    if (token == "(") ++depth;
                    else if (token == ")") --depth;
                    advance();
                }
                if (depth)
                    throw robix::DiagnosticFailure(error("Contract002", "Unclosed class invariant", name));
                expect(";");
                continue;
            }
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
                cls.fields.push_back({"", "[" + std::to_string(bytes) + " x i8]", {}, true});
                continue;
            }
            std::optional<uint64_t> requestedOffset;
            if (token == "Offset") {
                if (!packed || fieldsFinished)
                    throw robix::DiagnosticFailure(error("Struct001", "Invalid explicit field offset", "Offset requires a Packed Struct field"));
                advance();
                const auto count = parsedLiteral("UInt32", token, false, tokenStart, position);
                advance();
                expect(";");
                requestedOffset = std::stoull(count.operand);
            }
            const auto modifiers = readModifiers();
            if (requestedOffset) {
                const auto offset = *requestedOffset;
                if (offset > INT32_MAX || token != "Var" || modifiers.words.count("Static"))
                    throw robix::DiagnosticFailure(error("Struct001", "Invalid explicit field offset",
                        "Offset must precede an instance field and fit in the supported range"));
                uint64_t current = 0;
                for (const auto& item : cls.fields) {
                    const auto bytes = packedFieldSize(item.type);
                    if (bytes > offset - current)
                        throw robix::DiagnosticFailure(error("Struct001", "Invalid explicit field offset",
                            "Offset cannot overlap earlier storage"));
                    current += bytes;
                }
                if (offset != current)
                    cls.fields.push_back({"", "[" + std::to_string(offset - current) + " x i8]", {}, true});
            }
            const auto memberForm = memberSyntax.find(syntaxKey(token));
            if (memberForm != memberSyntax.end())
                expandSyntax(memberForm->first, memberForm->second, [&] { return true; });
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
                cls.fields.push_back({field, fieldType, ownership, false, writable, access, name});
                continue;
            }
            fieldsFinished = true;
            const bool property = contextual("Property");
            const auto methodSite = runtimeDiagnostics || warnRawExit ? sourceSpan() : robix::SourceSpan{};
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
                    auto paramType = token == "Arguments" && method == "Main" && shared && activePackage.empty() &&
                        legacyPackage.empty() && !freestanding ? entryArgumentType() : type();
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
            if (method == "Main" && shared && activePackage.empty() && legacyPackage.empty() && instance.empty() && !readingTestSubject) {
                if (property || access != Access::Public || structure || abstract || freestanding ||
                    (!signature.parameters.empty() && !takesEntryArguments(signature)) || (result != "Int32" && !exitCodeType(result)))
                    throw robix::DiagnosticFailure(error("Exit005", "Invalid static class entry point",
                        "declare a public Static Function Main on a concrete class with zero parameters or one Arguments parameter, and an Int32 or ExitCode result"));
                if (readingSourceFile || !classEntry.empty() || functions.count("Main") || !testFunctions.empty())
                    throw robix::DiagnosticFailure(error("Unit004", "Multiple application entry points", name + ".Main"));
                classEntry = name + ".Main";
                classEntryResult = result;
                classEntryTakesArguments = takesEntryArguments(signature);
                if (warnRawExit && result == "Int32") warnIntegerExit(methodSite);
            }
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
                cls.fields.push_back({method, result, {}, false, writable, access, name});
                continue;
            }
            if (writable)
                throw robix::DiagnosticFailure(error("Property001", "Invalid mutable property", "declare an automatic property or write an explicit Set accessor"));
            cls.methods[method] = {result, name, property, shared, abstractMethod, virtualMethod, signature, sealedMethod};
            if (virtualMethod && cls.virtualRoot.empty()) {
                cls.virtualRoot = name;
                virtualSnapshots.try_emplace(name);
            }
            cls.methods.at(method).access = access;
            if (abstractMethod) { expect(";"); continue; }
            expect("{");
            const bool accessorForm = property && (contextual("Get") || contextual("Set") || contextual("Public") || contextual("Private"));
            if (accessorForm) {
                const bool restricted = contextual("Private");
                if (restricted || contextual("Public")) {
                    if ((restricted && virtualMethod) || (!restricted && access != Access::Public))
                        throw robix::DiagnosticFailure(error("Property001", "Invalid getter visibility", method));
                    contextualKeyword(restricted ? "Private" : "Public");
                }
                if (!contextual("Get"))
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
                    const bool restricted = contextual("Private");
                    if (restricted || contextual("Public")) {
                        if (!restricted && access != Access::Public)
                            throw robix::DiagnosticFailure(error("Property001", "Invalid setter visibility", method));
                        contextualKeyword(restricted ? "Private" : "Public");
                    }
                    if (!contextual("Set") || shared || virtualMethod)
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
            const auto native = robix::nativeSymbol::member(name, method);
            claimNativeSymbol(native);
            auto body = entryStorage + instructions.lower();
            const auto debug = debugInfo.function(robix::nativeSymbol::displayType(native), native, methodSite, body);
            bodies += "define " + packageLinkage(hidden || !activePackage.empty()) + irType(result) + " @" +
                      native + "(" +
                      (shared ? "" : irType(name) + " %self" + (formalOperands.empty() ? "" : ", ")) +
                      formalOperands + ")" + debug + " {\n" + body + "}\n";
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
        for (const auto& field : cls.fields) {
            const auto nested = classes.find(field.type);
            const auto bytes = !field.ownership.empty() ? uint64_t{4} : nested == classes.end() ? 0 : nested->second.ownedBytes;
            if (bytes > SIZE_MAX - cls.ownedBytes)
                throw robix::DiagnosticFailure(error("Growth003", "Object storage size overflows", name));
            cls.ownedBytes += bytes;
        }
        definitions += aggregateDefinition(name, cls) + bodies;
        if (cls.destructor) {
            claimNativeSymbol(robix::nativeSymbol::unwind(name));
            const auto layout = irType(name);
            definitions += "define internal void @" + robix::nativeSymbol::unwind(name) + "(ptr nonnull %saved) {\n"
                           "  %object = load " + layout + ", ptr %saved\n"
                           "  call void @" + robix::nativeSymbol::destructor(name) + "(" + layout + " %object)\n"
                           "  ret void\n}\n";
        }
        const auto& stored = classes.emplace(name, std::move(cls)).first->second;
        if (stored.invariant) {
            const auto next = parserPosition();
            restorePosition(invariant);
            const auto layout = irType(name);
            for (size_t index = 0; index < stored.fields.size(); ++index) {
                const auto& field = stored.fields[index];
                if (field.padding || !field.ownership.empty()) continue;
                const auto value = emit("extractvalue " + layout + " %self, " + std::to_string(index));
                locals.emplace(field.name, Value{field.type, value});
            }
            verifyContractPredicate("Invariant");
            expect(";");
            definitions += "define internal void @" + name + ".$invariant(" + layout + " %self) {\n" +
                           entryStorage + instructions.lower() + "  ret void\n}\n";
            instructions.clear();
            entryStorage.clear();
            locals.clear();
            restorePosition(next);
        }
        if (baseDestructor) {
            claimNativeSymbol(robix::nativeSymbol::destructor(name));
            const auto parent = stored.base;
            const auto layout = irType(parent);
            declareCleanupRuntime();
            const auto subobject = asBase({name, "%self"}, parent, false);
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
        std::set<std::string> emitted;
        for (const auto& contract : stored.contracts)
            for (const auto& [method, required] : interfaces.at(contract)) {
                if (!emitted.insert(method).second) continue;
                const auto& result = required.signature.result;
                const auto& implementation = stored.methods.at(method);
                Value receiver{name, emit("load " + irType(name) + ", ptr %context")};
                std::vector<Value> forwarded;
                for (size_t index = 0; index < required.signature.parameters.size(); ++index)
                    forwarded.push_back({required.signature.parameters[index], "%arg" + std::to_string(index)});
                const auto formals = methodOperands(forwarded, "ptr %context");
                const auto value = callMember(receiver, method, implementation, forwarded);
                definitions += "define internal " + irType(result) + " " + thunkName(name, method) +
                               "(" + formals + ") {\n" + entryStorage + instructions.lower() + "  ret " + irType(result) +
                               " " + value.operand + "\n}\n";
                instructions.clear();
            }
    }

    std::set<std::string> genericFunctions;
    std::set<std::string> asyncFunctions;
    std::map<std::string, robix::SourceSpan> asyncSites;
    std::map<std::string, std::set<std::string>> functionConstraints;
    std::map<std::string, std::string> functionTypeDefaults;
    std::set<std::string> constantGenerics;
    std::set<std::string> infixFunctions;

    void verifyContractPredicate(const std::string& kind) {
        const auto site = sourceSpan();
        expect(kind); expect("(");
        const auto previous = std::exchange(constantBody, true);
        const auto wasPredicate = std::exchange(contractPredicate, true);
        const auto predicate = typedValue("Bool");
        contractPredicate = wasPredicate;
        constantBody = previous;
        expect(")");
        trapUnless(emit("xor i1 " + predicate.operand + ", true"), kind + "Failed", site);
    }

    bool hasClassInvariant(const std::string& type) const {
        for (auto cls = classes.find(type); cls != classes.end(); cls = classes.find(cls->second.base))
            if (cls->second.invariant) return true;
        return false;
    }

    void checkClassInvariants(const Value& object) {
        std::vector<std::string> ownerTypes;
        for (auto cls = classes.find(object.type); cls != classes.end(); cls = classes.find(cls->second.base))
            if (cls->second.invariant) ownerTypes.push_back(cls->first);
        for (auto owner = ownerTypes.rbegin(); owner != ownerTypes.rend(); ++owner) {
            const auto projected = asBase(object, *owner, false);
            instructions += "  call void @" + *owner + ".$invariant(" + irType(*owner) + " " + projected + ")\n";
        }
    }

    void registerPostcondition(const std::string& name, const Signature& signature, const std::string& arguments) {
        const auto helper = "@" + symbol(name) + ".$ensures";
        const auto priorInstructions = std::exchange(instructions, {});
        const auto priorStorage = std::exchange(entryStorage, {});
        const auto priorSlots = std::exchange(mutableSlots, {});
        const bool returnsValue = signature.result != "Void";
        if (locals.count("Result") || allocation("Result"))
            throw robix::DiagnosticFailure(error("Contract001", "Postcondition parameter conflicts with Result", name));
        if (returnsValue) locals.emplace("Result", Value{signature.result, "%result"});
        verifyContractPredicate("Ensures");
        if (returnsValue) locals.erase("Result");
        const auto result = returnsValue ? (arguments.empty() ? "" : ", ") + irType(signature.result) + " %result" : "";
        definitions += "define internal void " + helper + "(" + arguments + result + ") {\n" +
                       entryStorage + instructions.lower() + "  ret void\n}\n";
        instructions = priorInstructions;
        entryStorage = priorStorage;
        mutableSlots = priorSlots;
        functionPostcondition = {name, helper, arguments};
    }

    std::string taskLayout(const std::string& name) const {
        return "%task." + symbol(name);
    }

    void declareChannelRuntime() {
        if (channelRuntimeDeclared) return;
        channelRuntimeDeclared = true;
        definitions += R"(%robix.channel = type { i32, i32, i32, ptr }

define internal i1 @robix.channel.send(ptr %channel, i32 %value) {
  %countSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 0
  %headSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 1
  %capacitySlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 2
  %storageSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 3
  %count = load i32, ptr %countSlot
  %capacity = load i32, ptr %capacitySlot
  %full = icmp eq i32 %count, %capacity
  br i1 %full, label %blocked, label %ready
blocked:
  ret i1 false
ready:
  %head = load i32, ptr %headSlot
  %end = add i32 %head, %count
  %tail = urem i32 %end, %capacity
  %storage = load ptr, ptr %storageSlot
  %slot = getelementptr i32, ptr %storage, i32 %tail
  store i32 %value, ptr %slot
  %incremented = add i32 %count, 1
  store i32 %incremented, ptr %countSlot
  ret i1 true
}

define internal i64 @robix.channel.receive(ptr %channel) {
  %countSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 0
  %headSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 1
  %capacitySlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 2
  %storageSlot = getelementptr %robix.channel, ptr %channel, i32 0, i32 3
  %count = load i32, ptr %countSlot
  %empty = icmp eq i32 %count, 0
  br i1 %empty, label %blocked, label %ready
blocked:
  ret i64 4294967296
ready:
  %head = load i32, ptr %headSlot
  %storage = load ptr, ptr %storageSlot
  %slot = getelementptr i32, ptr %storage, i32 %head
  %value = load i32, ptr %slot
  %capacity = load i32, ptr %capacitySlot
  %next = add i32 %head, 1
  %wrapped = urem i32 %next, %capacity
  store i32 %wrapped, ptr %headSlot
  %decremented = sub i32 %count, 1
  store i32 %decremented, ptr %countSlot
  %encoded = zext i32 %value to i64
  ret i64 %encoded
}
)";
    }

    std::string taskField(const std::string& layout, const std::string& frame, size_t index) {
        return emit("getelementptr " + layout + ", ptr " + frame + ", i32 0, i32 " + std::to_string(index));
    }

    std::string taskResume(const std::string& name) const {
        return "@" + symbol(name) + ".$resume";
    }

    std::string taskDrop(const std::string& name) const {
        return "@" + symbol(name) + ".$drop";
    }

    static bool ownsTaskArguments(const Signature& signature) {
        return std::find(signature.parameters.begin(), signature.parameters.end(), "$OwnedCell") != signature.parameters.end();
    }

    void defineTaskResume(const std::string& name, const Signature& signature) {
        const auto layout = taskLayout(name);
        std::string fields = "i8";
        for (const auto& parameter : signature.parameters) fields += ", " + irType(parameter);
        const bool returnsValue = signature.result != "Void";
        if (returnsValue) fields += ", " + irType(signature.result);
        definitions += layout + " = type { " + fields + " }\n";

        const auto state = taskField(layout, "%frame", 0);
        const auto current = emit("load i8, ptr " + state);
        instructions += "  switch i8 " + current + ", label %invalid [ i8 0, label %schedule i8 1, label %execute i8 3, label %ready ]\n"
                        "schedule:\n  store i8 1, ptr " + state + "\n  ret i1 false\n"
                        "execute:\n  store i8 2, ptr " + state + "\n";
        std::vector<Value> arguments;
        for (size_t index = 0; index < signature.parameters.size(); ++index)
            arguments.push_back(loadValue(signature.parameters[index], taskField(layout, "%frame", index + 1)));
        const auto call = "call " + irType(signature.result) + " @" + symbol(name) + "(" + methodOperands(arguments) + ")";
        if (returnsValue) {
            const auto result = emit(call);
            storeValue({signature.result, result}, taskField(layout, "%frame", signature.parameters.size() + 1));
        } else {
            instructions += "  " + call + "\n";
        }
        instructions += "  store i8 3, ptr " + state + "\n  br label %ready\nready:\n  ret i1 true\ninvalid:\n";
        abortExecution(5);
        definitions += "define internal i1 " + taskResume(name) + "(ptr %frame) {\n" + instructions.lower() + "}\n";
        instructions.clear();

        const auto dropState = taskField(layout, "%frame", 0);
        if (ownsTaskArguments(signature)) {
            declareSystemAllocator();
            const auto previous = emit("load i8, ptr " + dropState);
            instructions += "  store i8 4, ptr " + dropState + "\n";
            const auto pending = emit("icmp ult i8 " + previous + ", 2");
            instructions.append(robix::ir::ConditionalBranch{pending, "dropArguments", "done"});
            instructions += "dropArguments:\n";
            for (size_t index = signature.parameters.size(); index > 0; --index) {
                if (signature.parameters[index - 1] != "$OwnedCell") continue;
                const auto argument = loadValue("$OwnedCell", taskField(layout, "%frame", index));
                instructions.append(robix::ir::FreeResource{argument.operand, "@free"});
            }
            instructions += "  br label %done\ndone:\n";
        } else {
            instructions += "  store i8 4, ptr " + dropState + "\n";
        }
        instructions += "  ret void\n";
        definitions += "define internal void " + taskDrop(name) + "(ptr %frame) {\n" + instructions.lower() + "}\n";
        instructions.clear();
    }

    void createTask(const std::string& name, const std::string& binding) {
        const auto& signature = functions.at(name);
        const auto arguments = readArguments(signature);
        const auto layout = taskLayout(name);
        const auto frame = reserveEntry(layout);
        instructions += "  store i8 0, ptr " + taskField(layout, frame, 0) + "\n";
        for (size_t index = 0; index < arguments.size(); ++index)
            storeValue(arguments[index], taskField(layout, frame, index + 1));
        for (const auto& argument : arguments)
            if (argument.type == "$OwnedCell") commitCellMove(argument, binding);
        Allocation task{binding, frame, false, {}, taskDrop(name), "task"};
        task.taskFunction = name;
        trackAllocation(std::move(task));
    }

    Value awaitTask(bool statement) {
        for (const auto& [name, local] : locals)
            if (!local.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Async006", "Borrow survives an Await boundary", name));
        for (const auto& item : allocations)
            if (item.kind == "guard")
                throw robix::DiagnosticFailure(error("Lock002", "Await is invalid while a mutex is held",
                    "leave the Lock block before awaiting a task"));
            else if (!item.address.empty() && !item.iteratorSource.empty())
                throw robix::DiagnosticFailure(error("Async006", "Borrowed iterator survives an Await boundary", item.name));
        expect("(");
        const auto leaf = identifier();
        auto* binding = allocation(leaf);
        const auto name = binding ? binding->taskFunction : locals.count(leaf) ? std::string{} : referenceName(leaf);
        if (!asyncFunctions.count(name))
            throw robix::DiagnosticFailure(error("Async002", "Await requires an Async call or a task binding", leaf));
        const auto& signature = functions.at(name);
        if ((signature.result == "Void") != statement)
            throw robix::DiagnosticFailure(error("Async002", "Await result used in the wrong context",
                signature.result == "Void" ? "await a Void task in statement position" : "use the awaited result"));
        const bool temporary = !binding;
        if (binding) {
            if (conditionalExpressionDepth)
                throw robix::DiagnosticFailure(error("Async005", "Task consumption in a conditional expression", leaf));
            requireCurrentScope(*binding);
            if (binding->address.empty())
                throw robix::DiagnosticFailure(error("Async005", "Task was already consumed", leaf));
        } else {
            createTask(name, "$task" + std::to_string(nextRegister));
            binding = &allocations.back();
        }
        const auto frame = binding->address;
        expect(")");
        instructions += "  ; robix.await\n";
        const auto id = std::to_string(nextRegister++);
        const auto poll = "taskPoll" + id, ready = "taskReady" + id;
        instructions += "  br label %" + poll + "\n" + poll + ":\n";
        const auto completed = emit("call i1 " + taskResume(name) + "(ptr " + frame + ")");
        instructions.append(robix::ir::ConditionalBranch{completed, ready, poll});
        instructions += ready + ":\n";
        releaseAllocation(*binding);
        if (temporary) allocations.pop_back();
        else binding->address.clear();
        if (statement) return {"Void", {}};
        return loadValue(signature.result, taskField(taskLayout(name), frame, signature.parameters.size() + 1));
    }

    void registerInfix(const std::string& name, const Signature& signature) {
        if (!parameterType.empty() || signature.parameters.size() != 2)
            throw std::runtime_error("infix functions require two concrete operands");
        infixFunctions.insert(name);
    }

    std::set<std::string> external;
    std::string symbol(const std::string& name) const {
        if (const auto bound = externalSymbols.find(name); bound != externalSymbols.end()) return bound->second;
        if (external.count(name)) return robix::nativeSymbol::external(name);
        if (const auto managed = managedSymbols.find(name); managed != managedSymbols.end()) return managed->second;
        if (name == "Main") return freestanding ? "main" : "Robix.Main";
        return robix::nativeSymbol::function(name);
    }

    bool unavailable(const std::string& name) const {
        return interruptHandlers.count(name) || dmaContracts.count(name) || allocators.count(name) || statementSyntax.count(name) || expressionSyntax.count(name) ||
               declarationSyntax.count(name) || typeSyntax.count(name) || modifierSyntax.count(name) || memberSyntax.count(name) ||
               patternSyntax.count(name) || operatorSyntax.count(name) || literalSyntax.count(name) ||
               grammarPatterns.count(name) || grammarExpansions.count(name) ||
               exitCodeType(name) || exitCatalogs.count(name) || rx_kernel_primitive(name.c_str()) || rx_reserved_word(name.c_str()) || typeTemplates.count(name) || enums.count(name) || interfaces.count(name) || classes.count(name) || functions.count(name) ||
               constants.count(name) || hostedGlobals.count(name) || nativeData.count(name) || linkerBoundaries.count(name) ||
               typeAliases.count(name) || unionVariants.count(name) || nativeUnions.count(name) || generators.count(name) ||
               packagePrefixes.count(name) || packageAttributes.count(name) || attributeClasses.count(name);
    }

    static bool takesEntryArguments(const Signature& signature) {
        return signature.parameters == std::vector<std::string>{"$EntryArguments"};
    }

    std::string entryArgumentType() {
        expect("Arguments");
        if (!entryArgumentsLayout) {
            entryArgumentsLayout = true;
            definitions += "%robix.arguments = type { i32, ptr }\n";
        }
        return "$EntryArguments";
    }

    void generatorDeclaration() {
        expect("Iterator"); expect("Function");
        const auto name = declarationName(identifier());
        if (unavailable(name) || name == "Main")
            throw robix::DiagnosticFailure(error("Iteration003", "Unavailable generator name", name));
        Signature signature;
        std::string parameters = "i32 %index";
        expect("(");
        while (token != ")") {
            const auto param = identifier();
            expect(":");
            const auto declared = type();
            if (!constantScalar(declared) && !enums.count(declared))
                throw robix::DiagnosticFailure(error("Iteration003", "Invalid generator argument type", "generator arguments must be scalars or enumerations"));
            const auto operand = "%generator.arg." + std::to_string(signature.names.size());
            if (!locals.emplace(param, Value{declared, operand}).second)
                throw robix::DiagnosticFailure(error("Iteration003", "Duplicate generator parameter", param));
            signature.names.push_back(param);
            signature.parameters.push_back(declared);
            parameters += ", " + irType(declared) + " " + operand;
            if (token == ")") break;
            expect(",");
            if (token == ")") throw robix::DiagnosticFailure(error("Iteration003", "Missing generator parameter", name));
        }
        expect(")"); expect(":");
        signature.result = type();
        if (!constantScalar(signature.result) && !enums.count(signature.result))
            throw robix::DiagnosticFailure(error("Iteration003", "Invalid yield type", "a generator yields scalars or enumerations"));
        expect("{");
        size_t count = 0;
        std::string dispatch;
        const ConditionalExpression conditional(conditionalExpressionDepth);
        while (token == "Yield") {
            if (count == 256)
                throw robix::DiagnosticFailure(error("Iteration003", "Too many yields", "a generator can declare up to 256 yields"));
            const auto label = "yield" + std::to_string(count);
            dispatch += "    i32 " + std::to_string(count++) + ", label %" + label + "\n";
            instructions += label + ":\n";
            advance();
            const auto result = typedValue(signature.result);
            expect(";");
            instructions += "  ret " + irType(result.type) + " " + result.operand + "\n";
        }
        if (!count)
            throw robix::DiagnosticFailure(error("Iteration003", "Generator has no yields", name));
        definitions += "define internal " + irType(signature.result) + " @" + name + ".$generator(" + parameters + ") {\n" +
                       entryStorage + "  switch i32 %index, label %invalid [\n" + dispatch + "  ]\n" +
                       instructions.lower() + "invalid:\n  unreachable\n}\n";
        instructions.clear(); entryStorage.clear(); locals.clear();
        std::string cleanupLayout;
        if (token == "Finally") {
            advance();
            cleanupLayout = "%generator." + name;
            std::string fields;
            for (size_t index = 0; index < signature.parameters.size(); ++index) {
                if (!fields.empty()) fields += ", ";
                const auto& parameter = signature.parameters[index];
                fields += irType(parameter);
                const auto address = emit("getelementptr " + cleanupLayout + ", ptr %context, i32 0, i32 " + std::to_string(index));
                locals.emplace(signature.names[index], loadValue(parameter, address));
            }
            const bool terminated = scopedBlock("Void");
            if (!terminated) instructions += "  ret void\n";
            definitions += cleanupLayout + " = type { " + fields + " }\n" +
                "define internal void @" + name + ".$generator.cleanup(ptr %context) {\n" +
                entryStorage + instructions.lower() + "}\n";
            instructions.clear(); entryStorage.clear(); locals.clear();
        }
        expect("}");
        generators.emplace(name, Generator{std::move(signature), count, std::move(cleanupLayout)});
    }

    void functionDeclaration(bool package, bool infix = false, bool foreign = false, bool overload = false,
                             bool unsafeDeclaration = false, bool compileTime = false, bool forward = false,
                             bool asynchronous = false, bool compileTimeOnly = false, const std::string& externalSymbol = {},
                             std::string abi = {}, bool assemblyOnly = false, NativeLinkage linkage = NativeLinkage::Default,
                             std::optional<std::string> cExport = std::nullopt, LibraryHook hook = LibraryHook::None) {
        auto attributes = std::exchange(appliedAttributes, {});
        const bool binary = abi == "Robix";
        if (binary && (activePackage.empty() || !trustedPackages.count(activePackage)))
            throw robix::DiagnosticFailure(error("Package007", "Untrusted binary package declaration",
                "authorize the package before resolving its precompiled functions"));
        if (foreign) requireLegacySyntax("Extern");
        if (foreign && (package || !packageScope.empty())) throw std::runtime_error("managed packages cannot declare native Extern callbacks");
        const auto declarationSite = runtimeDiagnostics || infix || warnRawExit || asynchronous || debugInfo.enabled
            ? sourceSpan() : robix::SourceSpan{};
        std::string convention;
        if (foreign && nativeConvention(token)) {
            if (!abi.empty())
                throw robix::DiagnosticFailure(error("Native003", "Conflicting calling convention declarations", token));
            abi = token;
            advance();
        }
        if (!abi.empty() && abi != "Cdecl" && !binary) {
            if (!abiTarget.empty())
                throw robix::DiagnosticFailure(error("Native003", "Calling convention requires x86-64", abi));
#if defined(_M_X64) || defined(__x86_64__)
            convention = abi == "Win64" ? "win64cc " : "x86_64_sysvcc ";
#else
            throw robix::DiagnosticFailure(error("Native003", "Calling convention requires an x86-64 target", abi));
#endif
        }
        expect("Function");
        const auto leaf = identifier();
        if ((cExport || linkage != NativeLinkage::Default) && (leaf == "Main" || token == "<"))
            throw robix::DiagnosticFailure(error("Native004", "Invalid native function attribute target", leaf));
        if ((linkage == NativeLinkage::Weak || linkage == NativeLinkage::Hidden) &&
            (windowsAbiTarget() || !packageScope.empty()))
            throw robix::DiagnosticFailure(error("Native004", "Native linkage requires an application function on ELF", leaf));
        if (asynchronous && (freestanding || leaf == "Main" || token == "<"))
            throw robix::DiagnosticFailure(error("Async001", "Invalid asynchronous function declaration",
                "Async requires a hosted concrete function other than Main"));
        const bool unsafeBody = unsafeDeclaration && !foreign;
        if (unsafeBody && (package || !packageScope.empty() || leaf == "Main" || token == "<"))
            throw robix::DiagnosticFailure(error("Unsafe001", "Invalid Unsafe function declaration",
                "declare an ordinary non-generic function outside a managed package or entry point"));
        if (compileTime && leaf == "Main")
            throw robix::DiagnosticFailure(error("Binding004", "Invalid constant function", "Main must be an ordinary function"));
        if (package && leaf == "Main") throw std::runtime_error("packages cannot declare the application entry point");
        const bool subjectMain = readingTestSubject && leaf == "Main";
        if (leaf == "Main" && readingSourceFile)
            throw robix::DiagnosticFailure(error("Unit005", "Supplemental source cannot declare Main", "put Main in the project's Entry file"));
        if (leaf == "Main" && !subjectMain && (!classEntry.empty() || !testFunctions.empty()))
            throw robix::DiagnosticFailure(error("Unit004", "Multiple application entry points",
                classEntry.empty() ? "a Test declaration supplies the entry point" : classEntry));
        const auto declaredName = subjectMain ? std::string("SubjectMain") :
            infix ? extensionName(leaf) : declarationName(leaf);
        auto name = declaredName;
        if (overload) {
            if (declaredName == "Main" || !functions.count(declaredName) || external.count(declaredName) || asyncFunctions.count(declaredName) ||
                unsafeFunctions.count(declaredName) || genericFunctions.count(declaredName) || constantGenerics.count(declaredName) ||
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
        if (asynchronous && completesForward)
            throw robix::DiagnosticFailure(error("Async001", "Async cannot complete a Forward declaration", name));
        if (unsafeBody && completesForward)
            throw robix::DiagnosticFailure(error("Unsafe001", "Unsafe function cannot complete a safe forward declaration", name));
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
            if (foreign && token == "...") {
                advance();
                if ((!usesWin64Convention(convention) && !usesSysVConvention(convention) &&
                     !usesWindowsArm64Convention(convention) && !usesLinuxArm64Convention(convention)) ||
                    sig.parameters.empty() || token != ")")
                    throw robix::DiagnosticFailure(error("Native003", "Invalid C variadic signature",
                        "declare ... last after at least one fixed parameter using a supported C convention"));
                sig.nativeVariadic = true;
                break;
            }
            const bool pack = token == "..." || contextual("Variadic");
            if (token == "...") advance();
            else if (pack) contextualKeyword("Variadic");
            const bool writable = token == "Mut";
            if (writable) advance();
            if (writable && token == "Mut")
                throw robix::DiagnosticFailure(error("Modifier001", "Duplicate modifier", "Mut"));
            const auto param = identifier();
            expect(":");
            std::string declared;
            if (token == "Channel" && nextLexeme().kind == robix::TokenKind::Operator) {
                requireLegacySyntax(token);
                if (writable || pack || foreign || forward || completesForward || infix || compileTime || overload ||
                    !parameterType.empty() || !constantParameter.empty() || leaf == "Main")
                    throw robix::DiagnosticFailure(error("Channel001", "Invalid channel parameter", param));
                advance(); expect("<"); expect("Int32"); expect(">");
                declared = "$Channel";
                declareChannelRuntime();
            } else if (token == "Owned") {
                if (writable || pack || foreign || forward || completesForward || infix || compileTime ||
                    overload || !parameterType.empty() || !constantParameter.empty())
                    throw robix::DiagnosticFailure(error("Call001", "Invalid ownership parameter", "Owned<Int32> requires an ordinary concrete function"));
                declared = ownedCellType();
            } else if (token == "Arguments" && leaf == "Main" && !freestanding && !writable && !pack) {
                declared = entryArgumentType();
            } else {
                declared = type(false, !foreign, false, !foreign);
            }
            if (pack) {
                if (writable || foreign || forward || completesForward || compileTime || infix || overload || asynchronous ||
                    !parameterType.empty() || !constantParameter.empty() || optional || token != ")" ||
                    declared != "Int32" || leaf == "Main" ||
                    std::find(sig.parameters.begin(), sig.parameters.end(), "$OwnedCell") != sig.parameters.end())
                    throw robix::DiagnosticFailure(error("Call001", "Invalid variadic parameter",
                                                        "declare ...name: Int32 last in an ordinary concrete function"));
                sig.variadic = true;
                declared = "$ArgumentPack";
            }
            const bool reference = declared.rfind("$Ref:", 0) == 0 || declared.rfind("$MutRef:", 0) == 0;
            if (asynchronous && (reference || interfaces.count(declared)))
                throw robix::DiagnosticFailure(error("Async006", "Task parameters cannot borrow from their caller", param));
            if (asynchronous && declared != "$Channel" && !transferableType(declared))
                throw robix::DiagnosticFailure(error("Async008", "Task parameter can share mutable state",
                    param + " requires a Transferable type"));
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
            else if (declared == "$Channel") trackAllocation({param, operand, false, {}, {}, "channel"});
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
            if (!foreign) args += irType(declared) + " " + operand;
            if (token != ",") break;
            advance();
            if (token == ")") throw std::runtime_error("expected parameter");
            if (!foreign) args += ", ";
        }
        expect(")");
        if (token == "->") advance();
        else expect(":");
        if (token == "Owned") {
            if (foreign || forward || completesForward || infix || overload || compileTime || asynchronous ||
                sig.variadic || !parameterType.empty() || !constantParameter.empty() || leaf == "Main")
                throw robix::DiagnosticFailure(error("Ownership003", "Invalid ownership result", "Owned<Int32> requires an ordinary concrete function"));
            sig.result = ownedCellType();
            if (token == "Throws")
                throw robix::DiagnosticFailure(error("Ownership003", "Invalid ownership result", "an owned result cannot be combined with Throws"));
        } else sig.result = type(true, false, false, false, true);
        if (assemblyOnly && (sig.variadic || token == "Throws" ||
            (sig.result != "Int32" && sig.result != "Void") ||
            std::any_of(sig.parameters.begin(), sig.parameters.end(), [](const auto& type) { return type != "Int32"; })))
            throw robix::DiagnosticFailure(error("Assembly003", "Invalid assembly function signature",
                "use Int32 parameters and an Int32 or Void result"));
        if (asynchronous && ((sig.result != "Void" && !cloneableType(sig.result)) || token == "Throws"))
            throw robix::DiagnosticFailure(error("Async003", "Invalid task result contract",
                "use Void or a cloneable value result; represent recoverable failures in the result value"));
        if (contextual("Where")) {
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
            if (freestanding || foreign || binary || infix || overload || leaf == "Main" ||
                !parameterType.empty() || !constantParameter.empty())
                throw std::runtime_error("Throws requires a hosted concrete Robix function");
            advance();
            sig.thrown = type();
            if (!exceptionType(sig.thrown)) throw std::runtime_error("Throws requires a user-defined enum or struct");
            args = checkedOperands(std::move(args), sig.result == "Void" ? "" : "%exception.result",
                                   "%exception.error");
        }
        if (!constantParameter.empty()) args = "i32 %const" + (args.empty() ? "" : ", " + args);
        if (leaf == "Main") {
            if ((!args.empty() && (freestanding || !takesEntryArguments(sig))) || !parameterType.empty() ||
                (sig.result != "Int32" && (freestanding || !exitCodeType(sig.result)))) {
                auto issue = error("Exit005", "Invalid application entry point",
                    freestanding ? "Main must take no arguments and return Int32 in freestanding code" :
                                   "Main must accept zero arguments or one Arguments collection and return ExitCode or Int32");
                issue.expected = freestanding ? "Int32" : "ExitCode or Int32";
                issue.actual = sig.result;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            if (warnRawExit && !freestanding && !foreign && sig.result == "Int32") warnIntegerExit(declarationSite);
        }
        if (sig.result == "$T" &&
            std::find(sig.parameters.begin(), sig.parameters.end(), "$T") == sig.parameters.end())
            throw std::runtime_error("generic return requires a borrowed parameter of its type");
        if (cExport) {
            if (cExport->empty()) *cExport = leaf;
            if (!robix::nativeSymbol::foreignName(*cExport) || !sig.thrown.empty() || sig.variadic ||
                (sig.result != "Void" && !foreignScalar(sig.result)) ||
                !std::all_of(sig.parameters.begin(), sig.parameters.end(), foreignScalar))
                throw robix::DiagnosticFailure(error("Native004", "Invalid C export",
                    "use a valid native name and fixed C scalar parameters and result"));
            claimNativeSymbol(*cExport);
        }
        const bool fixedBinary = parameterType.empty() && constantParameter.empty() && !sig.variadic &&
            sig.thrown.empty() && !asynchronous && !compileTime && !compileTimeOnly &&
            (sig.result == "Void" || foreignScalar(sig.result)) &&
            std::all_of(sig.parameters.begin(), sig.parameters.end(), foreignScalar);
        if (!activePackage.empty() && (binary || activePackage == standalonePackage)) {
            robix::PackageVersion version;
            if (!robix::PackageVersion::parse(packageVersions.at(activePackage), version))
                throw std::runtime_error("invalid package version for native symbol");
            const auto base = overload ? robix::nativeSymbol::overload(declaredName, sig.parameters) : declaredName;
            auto native = robix::nativeSymbol::packaged(base, activePackage, version.abiFamily());
            if (fixedBinary) native += robix::nativeSymbol::binarySignature(sig.parameters, sig.result);
            managedSymbols.emplace(name, std::move(native));
        }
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
            managedSymbols.emplace(name, robix::nativeSymbol::overload(declaredName, sig.parameters));
        }
        functions.emplace(name, sig);
        if (binary) {
            if (!fixedBinary || !attributes.empty())
                throw robix::DiagnosticFailure(error("Native003", "Invalid binary package signature",
                    "binary package declarations require fixed Robix scalar or pointer parameters and results"));
            expect(";");
            claimNativeSymbol(symbol(name));
            definitions += "declare " + irType(sig.result) + " @" + symbol(name) + "(" + args + ")\n";
            std::string parameterTypes;
            for (const auto& parameter : sig.parameters) {
                if (!parameterTypes.empty()) parameterTypes += ", ";
                parameterTypes += irType(parameter);
            }
            definitions += "; robix.binary.import " + symbol(name) + " " + irType(sig.result) +
                           " (" + parameterTypes + ")\n";
            locals.clear();
            activeFunction.clear();
            return;
        }
        if (hook == LibraryHook::Startup || hook == LibraryHook::HostedShutdown) {
            if (freestanding || readingTestSubject || !sig.parameters.empty() || sig.result != "Void" || !sig.thrown.empty())
                throw robix::DiagnosticFailure(error(hook == LibraryHook::Startup ? "Startup003" : "Shutdown001", "Invalid hosted lifecycle hook",
                    "declare a nonthrowing Function(): Void"));
            auto& unit = hostedUnits[hostedOwner()];
            (hook == LibraryHook::Startup ? unit.constructors : unit.shutdown).push_back(symbol(name));
        } else if (hook != LibraryHook::None) {
            if (!compilingLibrary || freestanding || (!activePackage.empty() && activePackage != standalonePackage) ||
                !sig.parameters.empty() || sig.result != "Void" || !sig.thrown.empty())
                throw robix::DiagnosticFailure(error("Native006", "Invalid native library hook",
                    "declare a hosted library's nonthrowing Function(): Void"));
            auto& entry = hook == LibraryHook::Init ? libraryInit : libraryShutdown;
            if (!entry.empty())
                throw robix::DiagnosticFailure(error("Native006", "Duplicate native library hook", leaf));
            entry = symbol(name);
        }
        if (compileTimeOnly) compileTimeOnlyFunctions.insert(name);
        if (asynchronous) {
            asyncFunctions.insert(name);
            asyncSites.emplace(name, declarationSite);
        }
        std::string transformation, intrinsic;
        uint64_t constantSteps = maximumConstantSteps, constantBytes = maximumConstantBytes;
        for (const auto& attribute : attributes) {
            if (attribute.name == "CompileTimeBudget") {
                if (!compileTime)
                    throw robix::DiagnosticFailure(error("Attribute002", "CompileTimeBudget requires a constant function", name));
                constantSteps = integerBits(attribute.arguments[0]);
                constantBytes = integerBits(attribute.arguments[1]);
                if (constantSteps > maximumConstantSteps || constantBytes > maximumConstantBytes)
                    throw robix::DiagnosticFailure(error("Attribute004", "CompileTimeBudget exceeds evaluator limits", name));
                continue;
            }
            const auto custom = attributeClasses.find(attribute.name);
            if (custom != attributeClasses.end()) {
                checkAttributeTarget(attribute, "Function");
                retainAttributeMetadata(attribute, "Function", name);
                const auto& transform = custom->second.transform;
                if (!transform.empty()) {
                    if (!transformation.empty() && transformation != transform)
                        throw robix::DiagnosticFailure(error("Attribute005", "Conflicting function transformations", name));
                    transformation = transform;
                }
                if (!custom->second.intrinsic.empty()) {
                    if (!intrinsic.empty())
                        throw robix::DiagnosticFailure(error("Attribute005", "Multiple intrinsics on one declaration", name));
                    if (activePackage != owningPackage(attribute.name))
                        throw robix::DiagnosticFailure(error("Attribute007", "Intrinsic requires its owning package", attribute.name));
                    intrinsic = custom->second.intrinsic;
                }
                if (custom->second.validation.check.empty()) continue;
            }
            const auto rule = attribute.name == "MemoryBudget" ? Validator{"StackLimit", integerBits(attribute.arguments.front())} :
                custom != attributeClasses.end() ? custom->second.validation : packageAttributes.at(attribute.name);
            if (foreign) throw std::runtime_error("package attributes require a Robix function body");
            if (rule.check == "ReturnsBool" && sig.result != "Bool") {
                auto issue = error("Package009", "Package validator rejected function", attribute.name + " requires a Bool result");
                issue.expected = "Bool";
                issue.actual = sig.result;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            if (rule.check == "NoAllocation") noAllocationContracts.insert(symbol(name));
            if (rule.check == "StackLimit") applyAttributeBudget(symbol(name), rule.limit, attribute.name == "MemoryBudget");
        }
        if (foreign) {
            if (leaf == "Main" || !parameterType.empty()) throw std::runtime_error("invalid extern declaration");
            auto aggregate = win64Aggregate(sig.result, convention);
            if (aggregate.empty()) aggregate = arm64AggregateResult(sig.result, convention);
            const auto sysvResult = sysvAggregate(sig.result, convention);
            const bool arm64Hfa = (usesWindowsArm64Convention(convention) || usesLinuxArm64Convention(convention)) &&
                                  classes.count(sig.result) &&
                                  arm64FloatingMembers(sig.result).has_value();
            if (sig.nativeVariadic && (!aggregate.empty() || sysvResult || arm64Hfa ||
                !std::all_of(sig.parameters.begin(), sig.parameters.end(), foreignScalar)))
                throw robix::DiagnosticFailure(error("Native003", "Invalid C variadic signature",
                    "variadic imports require fixed scalar parameters and a scalar or Void result"));
            if ((sig.result != "Void" && !foreignScalar(sig.result) && aggregate.empty() && !sysvResult && !arm64Hfa) ||
                !std::all_of(sig.parameters.begin(), sig.parameters.end(), [&](const std::string& type) {
                    return foreignScalar(type) || !win64Aggregate(type, convention).empty() ||
                           sysvAggregate(type, convention) || !arm64AggregateParameter(type, convention).empty();
                }))
                throw robix::DiagnosticFailure(error("Native003", "Unsupported C ABI type",
                    "use the target's supported C scalars, address-space-zero pointers or C aggregate parameters"));
            expect(";");
            activeFunction.clear();
            const auto native = externalSymbol.empty() ? robix::nativeSymbol::external(name) : externalSymbol;
            claimNativeSymbol(native);
            if (!externalSymbol.empty()) externalSymbols.emplace(name, native);
            external.insert(name);
            if (unsafeDeclaration) unsafeExternals.insert(name);
            if (!convention.empty()) callingConventions.emplace(name, convention);
            const std::string extension = foreignExtension(sig.result, convention);
            const bool sysvIndirect = sysvResult && sysvResult->memory;
            const bool indirect = aggregate == "ptr" || sysvIndirect;
            const auto result = indirect ? "void" : sysvResult ? sysvResultType(*sysvResult) :
                                aggregate.empty() ? irType(sig.result) : aggregate;
            args = foreignParameters(sig, convention, sysvIndirect);
            if (indirect) args = foreignResultPointer(sig.result, "%foreign.result", args);
            definitions += "declare " + convention + (extension.empty() ? "" : extension + " ") +
                result + " @" + symbol(name) + "(" + args + ") nounwind\n";
            locals.clear();
            return;
        }
        claimNativeSymbol(symbol(name));
        const auto enclosingUnsafe = std::exchange(insideUnsafeBlock, unsafeBody);
        functionThrows = sig.thrown;
        beginTrace(declaredName, declarationSite);
        if (token == "Requires") {
            requireLegacySyntax(token);
            if (compileTime || !intrinsic.empty())
                throw robix::DiagnosticFailure(error("Contract001", "Requires needs a runtime function body", name));
            verifyContractPredicate("Requires");
        }
        if (token == "Ensures") {
            requireLegacySyntax(token);
            if (compileTime || !intrinsic.empty() || !parameterType.empty() || !constantParameter.empty() ||
                sig.variadic || !sig.thrown.empty() || sig.result == "$OwnedCell" || sig.result == "Never")
                throw robix::DiagnosticFailure(error("Contract001", "Ensures requires a concrete runtime function with a value or Void result", name));
            registerPostcondition(name, sig, args);
        }
        const bool expression = token == "=>";
        if (!intrinsic.empty() && (token != ";" || asynchronous || compileTime || !constantParameter.empty() ||
            !parameterType.empty() || sig.result != "UInt32" || !sig.thrown.empty() ||
            sig.parameters != std::vector<std::string>{"UInt32", "UInt32"}))
            throw robix::DiagnosticFailure(error("Attribute007", "Invalid intrinsic declaration",
                "UnsignedMinimum requires a bodyless Function(UInt32, UInt32): UInt32"));
        if (expression && (compileTime || sig.result == "Void" || sig.result == "Never" || sig.result == "$OwnedCell"))
            throw robix::DiagnosticFailure(error("Call001", "Invalid expression-bodied function", "use a block body for this function"));
        if (!assemblyOnly) expect(!intrinsic.empty() ? ";" : expression ? "=>" : "{");
        if (unsafeBody) unsafeFunctions.insert(name);
        if (assemblyOnly) {
            const auto result = inlineAssembly(sig.result == "Void");
            expect(";");
            emitReturn(result);
        } else if (!intrinsic.empty()) {
            if (llvmIntrinsics.insert(intrinsic).second)
                definitions += "declare i32 " + intrinsic + "(i32, i32)\n";
            const auto result = emit("call i32 " + intrinsic + "(" + args + ")");
            emitReturn({"UInt32", result});
        } else if (expression) {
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
                body.line - 1, body.endColumn - 1, constantSteps, constantBytes});
        } else {
            if (!statements(sig.result) && !terminateWithError()) {
                if (asynchronous && sig.result == "Void" && token == "}") emitReturn({"Void", {}});
                else returnStatement(sig.result);
            }
        }
        if (!assemblyOnly && !expression && intrinsic.empty()) expect("}");
        functionPostcondition = {};
        traceFrame.clear();
        functionThrows.clear();
        insideUnsafeBlock = enclosingUnsafe;
        allocations.clear();
        auto body = entryStorage + instructions.lower();
        const auto debug = debugInfo.function(robix::nativeSymbol::displayType(declaredName), symbol(name), declarationSite, body);
        definitions += "define " + (name == "Main" && !freestanding ? "internal " : functionLinkage(linkage, declaredName)) +
                       (sig.thrown.empty() ? irType(sig.result) : "i1") + " @" + symbol(name) + "(" + args + ")" + transformation +
                       debug + " {\n" + body + "}\n";
        if (cExport) emitCExport(name, *cExport, sig);
        locals.clear();
        mutableSlots.clear();
        instructions.clear();
        entryStorage.clear();
        parameterType.clear();
        activeFunction.clear();
        if (asynchronous) defineTaskResume(name, sig);
    }

    bool immutableAssignment() {
        if (token.empty() || !rx_ident_start(token.front()) || mutableSlots.count(token) || nativeDataAssignment()) return false;
        const auto next = nextLexeme();
        if (next.kind != robix::TokenKind::Operator || !assignmentOperator(source.substr(next.start, next.end - next.start)))
            return false;
        if (locals.count(token) || constants.count(token) || hostedGlobals.count(token) ||
            nativeData.count(token) || linkerBoundaries.count(token)) return true;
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
        if (rawPointerType(type)) invalidPointerArithmetic(op, sourceSpan());
        const bool bitwise = op == "&=" || op == "|=" || op == "^=";
        if (integerWidth(type) && !bitwise) return arithmetic(opcode, prior, data, "Checked");
        if (bitwise && (integerWidth(type) || type == "Bool" || flagEnum(type)))
            data.operand = emit(opcode + " " + irType(type) + " " + prior.operand + ", " + data.operand);
        else if (!bitwise && floatType(type))
            data.operand = emit("f" + opcode + " " + irType(type) + " " + prior.operand + ", " + data.operand);
        else throw robix::DiagnosticFailure(error("Expression001", "Invalid compound assignment", op + " cannot be used with " + type));
        return data;
    }

    bool startsStatement() {
        return token == "{" || token == ";" || token == "Var" || token == "Mut" || token == "Let" || token == "Async" || token == "Await" ||
               token == "Asm" || token == "Release" || token == "DropShared" || token == "GroupReset" || token == "PushOwned" || token == "WriteCell" ||
               token == "WriteRef" || token == "EndBorrow" || token == "BufferWrite" || token == "IteratorWrite" ||
               token == "EndIteration" || token == "ScopeBudget" ||
               token == "PropagateFailure" || token == "TransferToNative" ||
               mutableSlots.count(token) || nativeDataAssignment() || allocation(token) || token == "Unsafe" || token == "If" ||
               (!functions.count(token) && !locals.count(token) && rawStatementName(token) &&
                nextLexeme().kind == robix::TokenKind::OpenParenthesis) ||
               (token == "Using" && !functions.count(token) && !locals.count(token)) ||
               (token == "Defer" && !functions.count(token) && !locals.count(token)) ||
               (token == "CancelTask" && !functions.count(token) && !locals.count(token)) ||
               (token == "DetachTask" && !functions.count(token) && !locals.count(token)) ||
               (token == "TaskScope" && !functions.count(token) && !locals.count(token)) ||
               (token == "Lock" && !functions.count(token) && !locals.count(token)) ||
               (token == "Match" && !functions.count(token) && !locals.count(token)) ||
               token == "While" || token == "Try" || token == "Report" || statementSyntax.count(syntaxKey(token)) ||
               alignmentAttributeAtCursor() || immutableAssignment() || voidCallAtCursor() || callAtCursor("$RecoverableResult");
    }

    bool alignmentAttributeAtCursor() const {
        if (token != "[") return false;
        const auto next = nextLexeme();
        return next.end - next.start == 5 && source.compare(next.start, 5, "Align") == 0;
    }

    std::string iteratorElement(const Allocation& iterator, const Value& index) {
        trapUnless(emit("icmp uge i32 " + index.operand + ", " + std::to_string(iterator.capacity)), "iteratorCurrent");
        return emit("getelementptr " + irType(iterator.elementType) + ", ptr " + iterator.address + ", i32 " + index.operand);
    }

    void checkArrayIndex(const Value& index, uint64_t length) {
        if (!literalOperand(index)) {
            trapUnless(emit("icmp uge i32 " + index.operand + ", " + std::to_string(length)), "bounds");
            return;
        }
        const auto offset = std::stoll(index.operand);
        if (offset < 0 || static_cast<uint64_t>(offset) >= length)
            throw robix::DiagnosticFailure(error("Expression002", "Array index out of bounds", index.operand));
    }

    void bindUsing(const std::string& terminator) {
        const auto before = allocations.size();
        variableDeclaration(terminator);
        if (allocations.size() != before + 1 || allocations.back().manual || allocations.back().cleanupNode.empty())
            throw robix::DiagnosticFailure(error("Ownership003", "Using requires an automatic resource", "initialize an owned resource"));
        allocations.back().scopeBound = true;
    }

    void requireTerminatedBoundary() {
        if (!token.empty() && token != "}")
            throw robix::DiagnosticFailure(error("Flow001", "Unreachable statement", "the preceding statement leaves this scope unconditionally"));
    }

    bool scopedBlock(const std::string& resultType, bool usingBinding = false) {
        if (blockDepth >= 128)
            throw robix::DiagnosticFailure(error("Flow001", "Block nesting limit", "lexical blocks exceed 128 nested levels"));
        struct BlockDepth {
            size_t& depth;
            explicit BlockDepth(size_t& value) : depth(value) { ++depth; }
            ~BlockDepth() { --depth; }
        } nesting(blockDepth);
        auto savedLocals = locals;
        auto savedSlots = mutableSlots;
        const auto outerScope = allocationScope;
        allocationScope = allocations.size();
        if (usingBinding) {
            expect("(");
            bindUsing(")");
        }
        expect("{");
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
        for (;;) {
            retireDeadBorrows();
            if (!startsStatement()) break;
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
        if (token != "Throw" && token != "Catch" && !functions.count(token) && !locals.count(token))
            diagnoseLanguageSyntax();
        return false;
    }

    bool exceptionType(const std::string& name) const {
        const auto found = classes.find(name);
        return enums.count(name) || (found != classes.end() && !found->second.destructor &&
            (found->second.structure || found->second.contracts.count("Robix.Core.Exception")));
    }

    void returnStatement(const std::string& resultType, size_t* expressionEnd = nullptr) {
        if (checkingExceptionAssertion)
            throw robix::DiagnosticFailure(error("Test006", "Return cannot leave an exception assertion", "finish the asserted block normally or throw"));
        if (cleanupBody)
            throw robix::DiagnosticFailure(error("Cleanup001", "Return is unavailable in a cleanup block", "let the cleanup block finish normally"));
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
        if (asyncFunctions.count(activeFunction) && (token == ";") != (resultType == "Void"))
            throw robix::DiagnosticFailure(error("Async004", "Return does not match the task result",
                resultType == "Void" ? "return without a value" : "return a value of type " + resultType));
        Value returned{resultType, {}};
        if (resultType == "$OwnedCell") {
            returned = moveCellInput();
            commitCellMove(returned, "the caller");
        } else if (resultType != "Void") returned = typedValue(resultType);
        if (expressionEnd) *expressionEnd = tokenStart;
        expect(";");
        requireTerminatedBoundary();
        emitReturn(returned);
    }

    void emitReturn(const Value& returned) {
        const auto& resultType = returned.type;
        if (returned.pointerOrigin)
            throw robix::DiagnosticFailure(error("Pointer004", "Cannot return a pointer to local storage",
                returned.pointerOrigin->owner));
        if (!functionPostcondition.helper.empty() && activeFunction == functionPostcondition.owner) {
            auto arguments = functionPostcondition.arguments;
            if (resultType != "Void") arguments = methodOperands({returned}, std::move(arguments));
            instructions += "  call void " + functionPostcondition.helper + "(" + arguments + ")\n";
        }
        cleanup();
        endTrace();
        if (functionThrows.empty()) {
            instructions += "  ret " + irType(resultType) + (resultType == "Void" ? "" : " " + returned.operand) + "\n";
        } else {
            if (resultType != "Void") storeValue(returned, "%exception.result");
            instructions += "  ret i1 false\n";
        }
    }

    void propagateFailure(const Value& result, const std::string& expected) {
        const auto type = classes.find(result.type);
        if (result.type != expected || type == classes.end() || !type->second.recoverableResult ||
            (type->second.fields.size() != 2 && type->second.fields.size() != 3) || type->second.fields.front().type != "Bool")
            throw robix::DiagnosticFailure(error("Result001", "Cannot propagate this result",
                "the enclosing function must return the same Recoverable result type"));
        const auto succeeded = emit("extractvalue " + irType(result.type) + " " + result.operand + ", 0");
        const auto id = std::to_string(nextRegister++);
        const auto failure = "resultFailure" + id, success = "resultSuccess" + id;
        instructions.append(robix::ir::ConditionalBranch{succeeded, success, failure});
        instructions += failure + ":\n";
        emitReturn(result);
        instructions += success + ":\n";
    }

    uint64_t packedFieldSize(const std::string& type) {
        if (const auto overlay = nativeUnions.find(type); overlay != nativeUnions.end()) return overlay->second.storage.size;
        if (const auto width = integerWidth(type)) return width / 8;
        if (type == "Bool") return 1;
        if (type == "Char" || type == "Float32") return 4;
        if (const auto enumeration = enums.find(type); enumeration != enums.end())
            return packedFieldSize(enumeration->second.underlying);
        if (type == "Float64") return 8;
        if (rawPointerType(type) || textType(type) || exitCodeType(type)) return ROBIX_TARGET_POINTER_BITS / 8;
        if (!type.empty() && type.front() == '[') return std::stoull(type.substr(1));
        if (const auto array = arrayTypes.find(type); array != arrayTypes.end()) {
            const auto size = packedFieldSize(array->second.first);
            if (size && array->second.second > UINT64_MAX / size)
                throw robix::DiagnosticFailure(error("Struct001", "Packed field size overflows", type));
            return size * array->second.second;
        }
        if (const auto aggregate = classes.find(type); aggregate != classes.end() && aggregate->second.packed) {
            uint64_t total = 0;
            for (const auto& field : aggregate->second.fields) {
                const auto size = packedFieldSize(field.type);
                if (size > UINT64_MAX - total)
                    throw robix::DiagnosticFailure(error("Struct001", "Packed field size overflows", type));
                total += size;
            }
            return total;
        }
        if (const auto native = x64CStorage(type)) return native->size;
        if (const auto aggregate = classes.find(type); aggregate != classes.end() &&
            aggregate->second.structure && aggregate->second.fields.empty()) return 0;
        throw robix::DiagnosticFailure(error("Struct001", "Cannot establish explicit field offset", "unsupported packed predecessor " + type));
    }

    void unwindResources(size_t depth) {
        for (size_t index = allocations.size(); index > depth; --index) {
            const auto& item = allocations[index - 1];
            if (needsRelease(item)) releaseAllocation(item);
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

    static std::string checkedOperands(std::string arguments, const std::string& result, const std::string& error) {
        if (!arguments.empty()) arguments += ", ";
        if (!result.empty()) arguments += "ptr nonnull " + result + ", ";
        return arguments + "ptr nonnull " + error;
    }

    Value checkedCall(const std::string& name, const Signature& signature, std::string args,
                      const robix::SourceSpan& site) {
        const auto suffix = std::to_string(nextRegister++);
        const auto failed = "callCatch" + suffix;
        const auto success = "callPass" + suffix;
        const auto errorSlot = reserveEntry(irType(signature.thrown));
        const auto resultSlot = signature.result == "Void" ? "" : reserveEntry(irType(signature.result));
        const auto status = emit("call i1 @" + symbol(name) + "(" +
                                 checkedOperands(std::move(args), resultSlot, errorSlot) + ")");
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
            if (cleanupBody && loopTargets.empty())
                throw robix::DiagnosticFailure(error("Cleanup001", "Loop transfer escapes cleanup", token + " requires a loop inside the cleanup block"));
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
        if (token != "Throw" && token != "Rethrow" && token != "Panic" && token != "Terminate") return false;
        requireLegacySyntax(token);
        if (cleanupBody && token != "Panic")
            throw robix::DiagnosticFailure(error("Cleanup001", "Control transfer escapes cleanup", token + " is invalid inside a cleanup block"));
        const bool panic = token == "Panic";
        const bool rethrow = token == "Rethrow";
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
            if (rethrow && caughtException.type.empty())
                throw robix::DiagnosticFailure(error("Exception002", "Rethrow outside a catch", "Rethrow requires an enclosing Catch"));
            const auto errorValue = rethrow ? caughtException : value();
            if (!exceptionType(errorValue.type) || errorValue.freshOwner)
                throw robix::DiagnosticFailure(error("Exception001", "Invalid exception payload",
                                                    "Throw requires an enum, struct, or copyable class implementing Robix.Core.Exception"));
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
        if (panic) abortExecution(6);
        else {
            if (llvmIntrinsics.insert("@rx_RobixUnhandledExit").second)
                definitions += "declare void @rx_RobixUnhandledExit(i32) noreturn\n";
            instructions += "  call void @rx_RobixUnhandledExit(i32 " +
                            std::to_string(RobixUnhandledExceptionStatus) + ")\n  unreachable\n";
        }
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

    struct ParserPosition { std::string word; size_t start, end; };

    ParserPosition parserPosition() const { return {token, tokenStart, position}; }

    void restorePosition(const ParserPosition& saved) {
        token = saved.word;
        tokenStart = saved.start;
        position = saved.end;
    }

    void skipBlock() {
        expect("{");
        size_t depth = 1;
        while (depth && !token.empty()) {
            if (token == "{") ++depth;
            else if (token == "}") --depth;
            advance();
        }
        if (depth) expect("}");
    }

    void registerCleanupBlock(bool block = true, bool disposes = false) {
        const auto start = parserPosition();
        const auto site = sourceSpan();
        if (block) skipBlock();
        else {
            size_t depth = 0;
            while (!token.empty() && (token != ";" || depth)) {
                if (token == "(" || token == "{" || token == "[") ++depth;
                else if (token == ")" || token == "}" || token == "]") {
                    if (!depth) break;
                    --depth;
                }
                advance();
            }
            expect(";");
        }
        const auto finish = parserPosition();
        std::set<std::string> referenced;
        bool selectedMember = false;
        for (auto offset = start.start; offset < finish.start;) {
            const auto item = robix::lex(source, offset);
            offset = item.end;
            if (item.trivia()) continue;
            if (item.kind == robix::TokenKind::Identifier && !selectedMember)
                referenced.insert(source.substr(item.start, item.end - item.start));
            selectedMember = item.kind == robix::TokenKind::Dot ||
                (item.kind == robix::TokenKind::Operator && source.compare(item.start, item.end - item.start, "?.") == 0);
        }
        const auto id = std::to_string(nextRegister++);
        const auto layout = "%cleanup.capture." + id;
        const auto action = "@robix.deferred." + id;
        const auto storage = reserveEntry(layout);
        std::string fields;
        std::vector<std::pair<std::string, std::string>> captures;
        for (const auto& [name, local] : locals) {
            if (!referenced.count(name)) continue;
            if (isLet(local) || local.type == "$T" || !local.borrowedFrom.empty() || !copyableType(local.type))
                throw robix::DiagnosticFailure(error("Cleanup002", "Invalid cleanup capture", name + " is not a copyable local"));
            checkBorrow(name);
            const auto field = std::to_string(captures.size());
            if (!fields.empty()) fields += ", ";
            fields += irType(local.type);
            const auto value = mutableSlots.count(name) ? loadValue(local.type, mutableSlots.at(name)) : local;
            storeValue(value, emit("getelementptr " + layout + ", ptr " + storage + ", i32 0, i32 " + field));
            captures.emplace_back(name, local.type);
        }
        definitions += layout + " = type { " + fields + " }\n";
        restorePosition(start);
        auto savedLocals = std::exchange(locals, {});
        auto savedSlots = std::exchange(mutableSlots, {});
        auto savedInstructions = std::exchange(instructions, {});
        auto savedStorage = std::exchange(entryStorage, {});
        auto savedAllocations = std::exchange(allocations, {});
        auto savedHandlers = std::exchange(catchTargets, {});
        auto savedException = std::exchange(caughtException, {});
        auto savedLoops = std::exchange(loopTargets, {});
        auto savedFunction = std::exchange(activeFunction, {});
        auto savedThrows = std::exchange(functionThrows, {});
        auto savedTrace = std::exchange(traceFrame, {});
        const auto savedScope = std::exchange(allocationScope, 0);
        const auto savedUnsafe = std::exchange(insideUnsafeBlock, false);
        const auto wasCleanup = std::exchange(cleanupBody, true);
        for (size_t index = 0; index < captures.size(); ++index) {
            const auto& [name, type] = captures[index];
            const auto field = emit("getelementptr " + layout + ", ptr %context, i32 0, i32 " + std::to_string(index));
            locals.emplace(name, loadValue(type, field));
        }
        bool terminated = false;
        if (disposes) {
            expect("Dispose"); expect("(");
            constexpr auto contract = "Robix.Core.Disposable";
            const auto resource = value();
            expect(")"); expect(";");
            const auto cls = classes.find(resource.type);
            const auto parent = interfaceParents.find(resource.type);
            if (resource.type != contract && (cls == classes.end() || !cls->second.contracts.count(contract)) &&
                (parent == interfaceParents.end() || !parent->second.count(contract)))
                throw robix::DiagnosticFailure(error("Cleanup004", "Invalid disposable resource", "expected Robix.Core.Disposable"));
            const auto receiver = interfaceValue(resource, contract);
            const auto layout = irType(contract);
            const auto context = emit("extractvalue " + layout + " " + receiver.operand + ", 0");
            const auto target = emit("extractvalue " + layout + " " + receiver.operand + ", 1");
            const auto success = emit("call i1 " + target + "(ptr " + context + ")");
            const auto failed = emit("xor i1 " + success + ", true");
            trapUnless(failed, "DisposeFailed", site);
        } else {
            terminated = block ? scopedBlock("Void") : statement("Void");
        }
        if (!terminated) instructions += "  ret void\n";
        definitions += "define internal void " + action + "(ptr %context) {\n" + entryStorage + instructions.lower() + "}\n";
        locals = std::move(savedLocals);
        mutableSlots = std::move(savedSlots);
        instructions = std::move(savedInstructions);
        entryStorage = std::move(savedStorage);
        allocations = std::move(savedAllocations);
        catchTargets = std::move(savedHandlers);
        caughtException = std::move(savedException);
        loopTargets = std::move(savedLoops);
        activeFunction = std::move(savedFunction);
        functionThrows = std::move(savedThrows);
        traceFrame = std::move(savedTrace);
        allocationScope = savedScope;
        insideUnsafeBlock = savedUnsafe;
        cleanupBody = wasCleanup;
        instructions += "  ; robix.deferred.cleanup " + action.substr(1) + "\n";
        trackAllocation({"$cleanup" + id, storage, false, {}, action, "cleanup"});
    }

    void tryStatement(const std::string& resultType) {
        requireLegacySyntax("Try");
        advance();
        if (freestanding) throw std::runtime_error("Try requires hosted exception handling");
        const auto first = parserPosition();
        skipBlock();
        std::string name, caught;
        ParserPosition handlerPosition{};
        if (token == "Catch") {
            advance(); expect("(");
            name = identifier();
            expect(":");
            caught = type();
            if (!exceptionType(caught) || locals.count(name) || allocation(name))
                throw robix::DiagnosticFailure(error("Exception002", "Invalid catch binding",
                                                    "Catch requires a fresh binding with a concrete exception type"));
            expect(")");
            handlerPosition = parserPosition();
            skipBlock();
        }
        const auto allocationCount = allocations.size();
        if (token == "Finally") {
            advance();
            registerCleanupBlock();
        } else if (caught.empty()) {
            throw robix::DiagnosticFailure(error("Exception002", "Missing exception handler", "Try requires Catch or Finally"));
        }
        const auto finish = parserPosition();
        restorePosition(first);
        expect("{");
        const auto suffix = std::to_string(nextRegister++);
        const auto handler = "caught" + suffix;
        const auto join = "tryEnd" + suffix;
        const auto slot = caught.empty() ? std::string{} : reserveEntry(irType(caught));
        const auto outerLocals = locals;
        const auto outerSlots = mutableSlots;
        const auto outerScope = allocationScope;
        allocationScope = allocations.size();
        if (!caught.empty()) catchTargets.push_back({caught, slot, handler, allocationScope});
        finishErrorBlock(resultType, join, allocationScope);
        if (!caught.empty()) {
            catchTargets.pop_back();
            locals = outerLocals;
            forgetLetTypes(locals);
            mutableSlots = outerSlots;
            restorePosition(handlerPosition);
            expect("{");
            instructions += handler + ":\n";
            auto enclosing = std::exchange(caughtException, loadValue(caught, slot));
            locals.emplace(name, caughtException);
            finishErrorBlock(resultType, join, allocationScope);
            caughtException = std::move(enclosing);
        }
        restorePosition(finish);
        allocationScope = outerScope;
        locals = outerLocals;
        forgetLetTypes(locals);
        mutableSlots = outerSlots;
        instructions += join + ":\n";
        cleanup(allocationCount);
        allocations.resize(allocationCount);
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

    Value testType(const Value& operand, const std::string& target) {
        if (isLet(operand))
            return {"Bool", letTypeTest(operand, target, "eq"), {}, false, {}, operand.operand, target};
        if (nullableType(operand.type) && operand.type == target + "?")
            return {"Bool", optionalPresent(operand), {}, false, {}, operand.operand, target};
        const auto cls = classes.find(operand.type);
        const auto inherited = interfaceParents.find(operand.type);
        const bool matches = operand.type == target || baseOf(target, operand.type) ||
                             (cls != classes.end() && cls->second.contracts.count(target)) ||
                             (inherited != interfaceParents.end() && inherited->second.count(target));
        if (matches) return {"Bool", "1"};
        if (cls == classes.end() || cls->second.virtualRoot.empty() ||
            (!baseOf(operand.type, target) && !interfaces.count(target))) return {"Bool", "0"};
        const auto& root = cls->second.virtualRoot;
        virtualTypeTests.emplace(root, target);
        const auto state = emit("extractvalue " + irType(operand.type) + " " + operand.operand + ", " +
                                std::to_string(cls->second.fields.size() + 1));
        const auto tag = emit("extractvalue " + virtualLayout(root) + " " + state + ", 0");
        return {"Bool", emit("call i1 @robix.is." + root + "." + target + "(i32 " + tag + ")")};
    }

    Value matchSubject() {
        expect("(");
        const ConditionalExpression branch(conditionalExpressionDepth);
        const auto subject = value();
        expect(")");
        if (subject.freshOwner || !subject.borrowedFrom.empty() || !copyableType(subject.type))
            throw robix::DiagnosticFailure(error("Match001", "Match cannot take ownership of its subject",
                "match a copyable value or read the payload through the existing owner or borrow"));
        expect("{");
        return subject;
    }

    struct PatternScope {
        std::map<std::string, Value>& locals;
        std::string name;
        std::string coverage;
        bool impossible = false;

        ~PatternScope() {
            if (!name.empty()) locals.erase(name);
        }
    };

    bool atPatternWord(const std::string& word) {
        if (word == "Where" ? contextual(word) : token == word) return true;
        const auto extension = patternSyntax.find(syntaxKey(token));
        return extension != patternSyntax.end() && extension->second == word;
    }

    void patternWord(const std::string& word) {
        const auto extension = patternSyntax.find(syntaxKey(token));
        if (extension != patternSyntax.end() && extension->second == word)
            expandSyntax(extension->first, word, [&] { advance(); return true; });
        else if (word == "Where") contextualKeyword(word);
        else expect(word);
    }

    void matchCase(const Value& subject, const std::string& body, const std::string& next, PatternScope& scope) {
        patternWord("Case");
        Value predicate;
        if (const auto sum = unionVariants.find(subject.type); sum != unionVariants.end() && !atPatternWord("Is")) {
            const auto& variants = sum->second.variants;
            const auto variant = std::find_if(variants.begin(), variants.end(), [&](const UnionVariant& item) { return item.name == token; });
            if (variant != variants.end() && nextLexeme().kind != robix::TokenKind::Dot) {
                advance();
                std::string binding;
                bool borrowed = false;
                if (!variant->payload.empty()) {
                    expect("(");
                    if (token == "Move" || token == "Mut" || token == "MutRef")
                        throw robix::DiagnosticFailure(error("Match005", "Invalid destructuring ownership mode",
                            "union payload patterns accept a copy or Ref(binding)"));
                    if (token == "Ref" && nextLexeme().kind == robix::TokenKind::OpenParenthesis) {
                        advance(); expect("(");
                        borrowed = true;
                    }
                    binding = identifier();
                    if (borrowed) expect(")");
                    expect(")");
                    if (locals.count(binding) || allocation(binding))
                        throw robix::DiagnosticFailure(error("Match004", "Pattern binding already declared", binding));
                }
                const auto layout = irType(subject.type);
                const auto tag = emit("extractvalue " + layout + " " + subject.operand + ", 0");
                const auto matches = emit("icmp eq i32 " + tag + ", " + std::to_string(std::distance(variants.begin(), variant)));
                scope.coverage = variant->name;
                instructions.append(robix::ir::ConditionalBranch{matches, body, next});
                instructions += body + ":\n";
                if (!binding.empty()) {
                    const auto payload = emit("extractvalue " + layout + " " + subject.operand + ", " + std::to_string(variant->field));
                    Value bound{variant->payload, payload};
                    if (borrowed) {
                        const auto storage = reserveEntry(irType(bound.type));
                        storeValue(bound, storage);
                        bound = {"$Ref:" + bound.type, storage, "$match:" + storage};
                    }
                    locals.emplace(binding, std::move(bound));
                    scope.name = std::move(binding);
                }
                return;
            }
        }
        if (atPatternWord("Is")) {
            patternWord("Is");
            predicate = testType(subject, type(false, true, true));
            if (predicate.operand == "1") scope.coverage = "*";
            scope.impossible = predicate.operand == "0";
            instructions.append(robix::ir::ConditionalBranch{predicate.operand, body, next});
            instructions += body + ":\n";
            return;
        }
        if (isLet(subject))
            throw robix::DiagnosticFailure(error("Match003", "Dynamic match requires a type pattern", "use Case Is Type for a Let subject"));
        const auto candidate = typedValue(subject.type);
        if (token == "..<" || token == "..=") {
            const bool inclusive = token == "..=";
            if (!integerWidth(subject.type) && subject.type != "Char")
                throw robix::DiagnosticFailure(error("Match003", "Invalid range pattern", "expected an integer or Char subject"));
            advance();
            const auto end = typedValue(subject.type);
            if (literalOperand(candidate) && literalOperand(end)) {
                const bool signedValues = subject.type.front() == 'I';
                const bool reversed = signedValues ? std::stoll(candidate.operand) > std::stoll(end.operand) :
                                                    integerBits(candidate) > integerBits(end);
                scope.impossible = reversed || (!inclusive && candidate.operand == end.operand);
            }
            const auto lower = orderComparison(">=", subject, candidate);
            const auto upper = orderComparison(inclusive ? "<=" : "<", subject, end);
            predicate = {"Bool", emit("and i1 " + lower.operand + ", " + upper.operand)};
        } else {
            if (literalOperand(candidate)) scope.coverage = candidate.operand;
            predicate = equalValues(subject, candidate);
        }
        instructions.append(robix::ir::ConditionalBranch{predicate.operand, body, next});
        instructions += body + ":\n";
    }

    void endMatch() {
        if (atPatternWord("Default") || atPatternWord("Case"))
            throw robix::DiagnosticFailure(error("Match002", "Match branch after Default", "Default is the final branch"));
        expect("}");
    }

    bool matchGuard(const std::string& next) {
        if (!atPatternWord("Where")) return false;
        patternWord("Where");
        expect("(");
        const auto guard = typedValue("Bool");
        expect(")");
        const auto accepted = "matchGuard" + std::to_string(nextRegister++);
        instructions.append(robix::ir::ConditionalBranch{guard.operand, accepted, next});
        instructions += accepted + ":\n";
        return true;
    }

    bool matchCovered(const Value& subject, const std::set<std::string>& coverage) const {
        const auto sum = unionVariants.find(subject.type);
        return coverage.count("*") || (subject.type == "Bool" && coverage.count("0") && coverage.count("1")) ||
            (sum != unionVariants.end() && std::all_of(sum->second.variants.begin(), sum->second.variants.end(),
                [&](const UnionVariant& variant) { return coverage.count(variant.name); }));
    }

    void requireMatchCoverage(const Value& subject, const std::set<std::string>& coverage) {
        if (!matchCovered(subject, coverage))
            throw robix::DiagnosticFailure(error("Match006", "Non-exhaustive match", "add a Default branch or cover each possible value"));
        instructions += "  unreachable\n";
    }

    void checkPatternReachability(const Value& subject, const std::set<std::string>& coverage,
                                  const PatternScope* pattern, const robix::SourceSpan& site) {
        if (!matchCovered(subject, coverage) &&
            (!pattern || (!pattern->impossible && (pattern->coverage.empty() || !coverage.count(pattern->coverage))))) return;
        auto issue = error("Match007", "Unreachable match branch", "the pattern cannot match or is already covered");
        issue.span = site;
        throw robix::DiagnosticFailure(std::move(issue));
    }

    Value matchExpression(const std::string& context) {
        const auto subject = matchSubject();
        const ConditionalExpression branch(conditionalExpressionDepth);
        const auto join = "matchValue" + std::to_string(nextRegister++);
        std::string resultType, slot;
        std::set<std::string> coverage;
        const auto arm = [&] {
            expect("=>");
            const auto result = concreteValue(value(resultType.empty() ? context : resultType));
            if (result.freshOwner || !result.borrowedFrom.empty() || !copyableType(result.type) || result.type == "Void" ||
                (!resultType.empty() && result.type != resultType))
                throw robix::DiagnosticFailure(error("Match001", "Invalid match result", "all branches must produce the same copyable value type"));
            if (resultType.empty()) {
                resultType = result.type;
                slot = reserveEntry(irType(resultType));
            }
            expect(";");
            storeValue(result, slot);
            instructions += "  br label %" + join + "\n";
        };
        while (atPatternWord("Case")) {
            const auto site = sourceSpan();
            const auto id = std::to_string(nextRegister++);
            const auto next = "matchNext" + id;
            PatternScope scope{locals, {}, {}};
            matchCase(subject, "matchArm" + id, next, scope);
            checkPatternReachability(subject, coverage, &scope, site);
            if (!matchGuard(next) && !scope.coverage.empty()) coverage.insert(scope.coverage);
            arm();
            instructions += next + ":\n";
        }
        if (atPatternWord("Default")) { checkPatternReachability(subject, coverage, nullptr, sourceSpan()); patternWord("Default"); arm(); }
        else requireMatchCoverage(subject, coverage);
        endMatch();
        instructions += join + ":\n";
        return loadValue(resultType, slot);
    }

    bool matchStatement(const std::string& resultType) {
        requireLegacySyntax(token);
        advance();
        const auto subject = matchSubject();
        const auto join = "matchEnd" + std::to_string(nextRegister++);
        bool reachesJoin = false;
        std::set<std::string> coverage;
        const auto arm = [&] {
            if (!scopedBlock(resultType)) {
                reachesJoin = true;
                instructions += "  br label %" + join + "\n";
            }
        };
        while (atPatternWord("Case")) {
            const auto site = sourceSpan();
            const auto id = std::to_string(nextRegister++);
            const auto next = "matchNext" + id;
            PatternScope scope{locals, {}, {}};
            {
                const ConditionalExpression branch(conditionalExpressionDepth);
                matchCase(subject, "matchArm" + id, next, scope);
                checkPatternReachability(subject, coverage, &scope, site);
                if (!matchGuard(next) && !scope.coverage.empty()) coverage.insert(scope.coverage);
            }
            arm();
            instructions += next + ":\n";
        }
        if (atPatternWord("Default")) { checkPatternReachability(subject, coverage, nullptr, sourceSpan()); patternWord("Default"); arm(); }
        else requireMatchCoverage(subject, coverage);
        endMatch();
        if (reachesJoin) instructions += join + ":\n";
        return !reachesJoin;
    }

    bool loopStatement(const std::string& resultType) {
        const auto loopStart = tokenStart;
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
                if (token == "...") {
                    advance();
                    inclusive = true;
                    limit = {"Int32", std::to_string(INT32_MAX)};
                } else {
                    inclusive = token == "..=";
                    expect(inclusive ? "..=" : "..<");
                    limit = typedValue("Int32");
                }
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
        loopTargets.push_back({counted || range ? step : infinite ? body : test, end, allocations.size(), loopStart});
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
        if (token == "TransferToNative") {
            requireLegacySyntax(token);
            const auto site = sourceSpan();
            advance(); expect("(");
            const auto name = identifier();
            if (!nativeOwnershipSinks.count(name)) {
                auto issue = error("Native004", "Missing native ownership-transfer contract", name);
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            expect(",");
            const auto owner = moveCellInput(false, nativeOwnershipSinks.at(name));
            expect(")"); expect(";");
            commitCellMove(owner, name);
            instructions += "  call void @" + symbol(name) + "(ptr " + owner.operand + ")\n";
            return false;
        }
        if (token == "Lock" && !functions.count(token) && !locals.count(token)) {
            requireLegacySyntax(token);
            const auto site = sourceSpan();
            advance(); expect("(");
            const auto name = identifier();
            const auto address = handle(name, "mutex").address;
            expect(")");
            if (allocation("$lock:" + name))
                throw robix::DiagnosticFailure(error("Lock002", "Mutex is already held by this scope", name));
            if (!mutexReleaseDeclared) {
                mutexReleaseDeclared = true;
                definitions += "define internal void @robix.mutex.release(ptr %mutex) {\n"
                               "  store atomic i32 0, ptr %mutex release, align 4\n  ret void\n}\n";
            }
            const auto previous = emit("atomicrmw xchg ptr " + address + ", i32 1 acquire, align 4");
            trapUnless(emit("icmp ne i32 " + previous + ", 0"), "LockBusy", site);
            const auto lock = allocations.size();
            trackAllocation({"$lock:" + name, address, false, {}, "@robix.mutex.release", "guard"});
            instructions += "  ; robix.lock.begin\n";
            const auto terminated = scopedBlock(resultType);
            instructions += "  ; robix.lock.end\n";
            if (!terminated) cleanup(lock);
            allocations.resize(lock);
            return terminated;
        }
        if (token == "Defer" && !functions.count(token) && !locals.count(token)) {
            requireLegacySyntax(token);
            advance();
            if (token == "Release") {
                advance(); expect("(");
                const auto name = identifier();
                expect(")"); expect(";");
                auto& owner = liveAllocation(name);
                requireCurrentScope(owner);
                if (!owner.manual)
                    throw robix::DiagnosticFailure(error("Cleanup004", "Deferred release requires a manual allocation", name));
                auto pending = owner;
                unregisterCleanup(owner);
                allocations.erase(allocations.begin() + (&owner - allocations.data()));
                pending.manual = false;
                pending.deferredRelease = true;
                trackAllocation(std::move(pending));
                return false;
            }
            const bool block = token == "{";
            const bool disposes = token == "Dispose" && !functions.count(token);
            if (!block && !disposes && token != "Unsafe" && !voidCallAtCursor())
                throw robix::DiagnosticFailure(error("Cleanup003", "Invalid deferred action", "use a cleanup block or a Void call"));
            registerCleanupBlock(block, disposes);
            return false;
        }
        if (token == "PropagateFailure") {
            advance(); expect("(");
            const auto result = concreteValue(value());
            expect(")"); expect(";");
            propagateFailure(result, resultType);
            return false;
        }
        if (token == "EndIteration") {
            advance(); expect("(");
            auto& iterator = handle(identifier(), "iterator");
            requireCurrentScope(iterator);
            expect(")"); expect(";");
            if (needsRelease(iterator)) releaseAllocation(iterator);
            iterator.address.clear();
            return false;
        }
        if (token == "IteratorWrite") {
            advance(); expect("(");
            const auto iterator = handle(identifier(), "iterator");
            if (!iterator.mutableIterator)
                throw robix::DiagnosticFailure(error("Iteration002", "Iterator is read-only", "use MutIterate to write the current element"));
            expect(",");
            const auto address = iteratorElement(iterator, loadValue("Int32", iterator.cursor));
            const auto element = typedValue(iterator.elementType);
            expect(")"); expect(";");
            storeValue(element, address);
            return false;
        }
        if (alignmentAttributeAtCursor()) {
            advance(); expect("Align"); expect("(");
            const auto alignment = storageAlignment();
            expect(")"); expect("]");
            if (alignmentAttributeAtCursor())
                throw robix::DiagnosticFailure(error("Layout001", "Duplicate storage alignment", "use one Align attribute per binding"));
            if (token != "Var" && token != "Mut")
                throw robix::DiagnosticFailure(error("Layout001", "Invalid alignment target", "Align applies to a stack storage declaration"));
            variableDeclaration(";", alignment);
            return false;
        }
        if (token == "Try") { tryStatement(resultType); return false; }
        if (token == "Using" && !functions.count(token) && !locals.count(token)) {
            requireLegacySyntax(token);
            advance();
            if (token == "(") return scopedBlock(resultType, true);
            if (token != "Var")
                throw robix::DiagnosticFailure(error("Cleanup003", "Invalid Using declaration", "use Using Var or Using (Var ...)"));
            bindUsing(";");
            return false;
        }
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
        if (token == "Asm") {
            requireLegacySyntax(token);
            if (insideUnsafeBlock) {
                inlineAssembly(true);
                expect(";");
                return false;
            }
            throw std::runtime_error("Asm syntax requires an unsafe assembly backend; instructions cannot be verified");
        }
        if (token == "Await") {
            primary(true);
            expect(";");
            return false;
        }
        if (token == "DetachTask" && !functions.count(token) && !locals.count(token)) {
            primary(true);
            return false;
        }
        if (token == "TaskScope" && !functions.count(token) && !locals.count(token)) {
            requireLegacySyntax(token);
            if (cleanupBody)
                throw robix::DiagnosticFailure(error("Async007", "TaskScope is invalid in cleanup", "create child tasks in the parent body"));
            advance();
            return scopedBlock(resultType);
        }
        if (token == "CancelTask" && !functions.count(token) && !locals.count(token)) {
            requireLegacySyntax(token);
            advance(); expect("(");
            const auto name = identifier();
            expect(")"); expect(";");
            auto* task = allocation(name);
            if (!task || task->kind != "task" || task->address.empty())
                throw robix::DiagnosticFailure(error("Async005", "Cancellation requires a live task binding", name));
            requireCurrentScope(*task);
            releaseAllocation(*task);
            task->address.clear();
            return false;
        }
        const auto extension = statementSyntax.find(syntaxKey(token));
        if (extension != statementSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { return statement(resultType); });
        if (token == "If") return conditionalStatement(resultType);
        if (token == "Match" && !functions.count(token) && !locals.count(token)) return matchStatement(resultType);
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
        if (token == "EndBorrow") {
            advance(); expect("(");
            const auto name = identifier();
            expect(")"); expect(";");
            const auto binding = locals.find(name);
            if (binding == locals.end() || binding->second.borrowedFrom.empty())
                throw robix::DiagnosticFailure(error("Borrow002", "Expected an active borrow", name));
            binding->second = {"$EndedBorrow", ""};
            return false;
        }
        if (token == "GroupReset") {
            advance(); expect("(");
            const auto address = handle(identifier(), "group").address;
            expect(")"); expect(";");
            declareMemoryService("@rx_mem_group_reset", "void", "ptr");
            instructions += "  call void @rx_mem_group_reset(ptr " + address + ")\n";
            return false;
        }
        if (token == "PushOwned") {
            advance(); expect("(");
            const auto name = identifier();
            const auto address = handle(name, "owned stack").address;
            expect(",");
            const auto cell = moveCellInput();
            expect(")"); expect(";");
            declareMemoryService("@rx_mem_owned_push", "i1", "ptr, ptr");
            const auto inserted = emit("call i1 @rx_mem_owned_push(ptr " + address + ", ptr " + cell.operand + ")");
            trapUnless(emit("xor i1 " + inserted + ", true"), "capacity");
            commitCellMove(cell, name);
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
            const auto name = identifier();
            auto& item = liveAllocation(name);
            if (release) {
                requireCurrentScope(item);
                if (!item.manual) throw std::runtime_error("Release requires a manual allocation");
                releaseAllocation(item);
                item.address.clear();
                item.ownershipTrace.push_back({"Ownership released here", site});
            } else {
                checkCellBorrow(name, true);
                expect(",");
                const auto data = typedValue("Int32");
                const auto& destination = liveAllocation(name);
                checkCellBorrow(name, true);
                storeValue(data, destination.address, 1);
            }
            expect(")"); expect(";");
            return false;
        }
        if (!functions.count(token) && !locals.count(token) && rawStatementName(token) &&
            nextLexeme().kind == robix::TokenKind::OpenParenthesis) {
            if (!insideUnsafeBlock) unsafeBoundaryRequired(token, sourceSpan());
            rawStatement(token);
            expect(";");
            return false;
        }
        if (token == "Unsafe") {
            requireUnsafeContext();
            advance();
            if (token == "{") {
                const auto enclosing = std::exchange(insideUnsafeBlock, true);
                const auto terminated = scopedBlock(resultType);
                insideUnsafeBlock = enclosing;
                return terminated;
            }
            expect("(");
            if (token == "Asm") {
                inlineAssembly(true);
                expect(")"); expect(";");
                return false;
            }
            if (external.count(token) || unsafeFunctions.count(token)) {
                if (unsafeCall(true).type != "Void")
                    throw std::runtime_error("Unsafe statement requires a Void call");
                expect(")"); expect(";");
                return false;
            }
            if (!rawStatementName(token)) throw std::runtime_error("expected a supported Unsafe statement");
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
        if (callAtCursor("$RecoverableResult")) {
            const auto site = sourceSpan();
            const auto result = value();
            expect(";");
            const auto type = classes.find(result.type);
            if (type != classes.end() && type->second.recoverableResult) {
                auto issue = error("Result003", "Result discarded", "this operation can return a failure that the caller does not inspect");
                issue.severity = robix::Severity::Warning;
                issue.span = site;
                issue.suggestion = "Inspect Succeeded or call PropagateFailure in a compatible Result-returning function.";
                report(issue);
            }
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
        if (nativeDataAssignment()) {
            const auto name = identifier();
            const auto& data = nativeData.at(name);
            const auto slot = "@robix.data." + name;
            const auto op = token;
            advance();
            markNativeDataAccess(data.kind);
            const auto prior = op == "=" ? Value{} : loadValue(data.type, slot);
            auto assigned = typedValue(data.type);
            expect(";");
            if (op != "=") assigned = applyCompound(op, prior, assigned);
            storeValue(assigned, slot);
            return false;
        }
        if (mutableSlots.count(token)) {
            const auto name = identifier();
            checkBorrow(name, true);
            if (token == ".") {
                assignField(name);
                return false;
            }
            auto type = locals.at(name).type;
            auto slot = mutableSlots.at(name);
            while (token == "[") {
                if (type.rfind("$Set$", 0) == 0)
                    throw robix::DiagnosticFailure(error("Collection001", "Set indexing is unavailable", "use SetContains to test membership"));
                const auto array = arrayTypes.find(type);
                if (array == arrayTypes.end())
                    throw robix::DiagnosticFailure(error("Expression002", "Invalid index assignment", "indexed assignment requires a mutable Array"));
                advance();
                const auto index = typedValue("Int32");
                expect("]");
                checkArrayIndex(index, array->second.second);
                slot = emit("getelementptr " + irType(type) + ", ptr " + slot + ", i32 0, i32 " + index.operand);
                type = array->second.first;
            }
            if (!assignmentOperator(token)) expect("=");
            const auto op = token;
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
        if (allocation(token)) {
            const auto name = identifier();
            expect("=");
            if (token != "Move")
                throw robix::DiagnosticFailure(error("Ownership003", "Ownership transfer requires Move",
                    "cannot reassign ownership binding '" + name + "' without Move(source)"));
            auto& target = liveAllocation(name);
            requireCurrentScope(target);
            if (target.kind != "cell" || target.manual || target.release != "@free")
                throw robix::DiagnosticFailure(error("Ownership003", "Unsupported owner assignment", "assignment requires an automatic standard cell"));
            const auto replacement = moveCellInput();
            if (replacement.borrowedFrom == "$cell:" + name)
                throw robix::DiagnosticFailure(error("Ownership003", "Self-move is invalid", name));
            expect(";");
            auto next = *allocation(replacement.borrowedFrom.substr(6));
            commitCellMove(replacement, name);
            releaseAllocation(target);
            allocations.erase(allocations.begin() + (&target - allocations.data()));
            next.name = name;
            trackAllocation(std::move(next));
            return false;
        }
        if (immutableAssignment()) {
            const bool local = locals.count(token);
            auto issue = error(local ? "Binding002" : "Binding003", "Cannot assign to an immutable binding",
                               local || hostedGlobals.count(token) || nativeData.count(token) || linkerBoundaries.count(token) ?
                               "the binding '" + token + "' is immutable" :
                               "'" + token + "' is a compile-time constant");
            if (local) issue.suggestion = "Use Mut Var for a binding that needs reassignment.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        variableDeclaration(";");
        return false;
    }

    void variableDeclaration(const std::string& terminator, uint64_t alignment = 0) {
        const auto declaration = tokenStart;
        const bool writable = token == "Mut";
        if (writable) advance();
        if (writable && token == "Mut")
            throw robix::DiagnosticFailure(error("Modifier001", "Duplicate modifier", "Mut"));
        expect("Var");
        const auto name = identifier();
        std::string declared, taskResult;
        if (token == ":") {
            advance();
            if (token == "Task" && nextLexeme().kind == robix::TokenKind::Operator) {
                advance(); expect("<");
                taskResult = type(true);
                expect(">");
            } else {
                declared = token == "Owned" ? ownedCellType() : type(false, false, false, true);
            }
        }
        if (token == ";" || token == ",") {
            auto issue = error("Binding001", "Variable declaration requires one initialized binding",
                               token == ";" ? "declare '" + name + "' with an initializer" : "declare each variable separately");
            issue.suggestion = "Use Var name = value; or Var name: Type = value;.";
            throw robix::DiagnosticFailure(std::move(issue));
        }
        expect("=");
        if (locals.count(name) || allocation(name))
            throw std::runtime_error("duplicate local '" + name + "'");
        if (name == inspectSession && activeFunction == "Main" && token == "(") {
            const auto cursor = parserPosition();
            advance();
            if (voidCallAtCursor()) {
                primary(true);
                expect(")"); expect(terminator);
                std::cerr << "SessionType Void\n";
                return;
            }
            restorePosition(cursor);
        }
        if (alignment && (allocationInitializer(token) ? token != "Buffer" : !writable))
            throw robix::DiagnosticFailure(error("Layout001", "Invalid alignment target", "Align requires Buffer storage or a Mut Var"));
        if (token == "Channel" && !functions.count(token) && !locals.count(token) && !allocation(token) &&
            nextLexeme().kind == robix::TokenKind::OpenParenthesis) {
            requireLegacySyntax(token);
            if (writable || !declared.empty() || !taskResult.empty())
                throw robix::DiagnosticFailure(error("Channel001", "Invalid channel binding", "use an inferred immutable Var"));
            advance(); expect("(");
            const auto capacity = collectionLength(1, 4096);
            expect(")"); expect(terminator);
            const auto capacityText = std::to_string(capacity);
            const auto storage = reserveEntry("[" + capacityText + " x i32]");
            declareChannelRuntime();
            const auto channel = reserveEntry("%robix.channel");
            instructions += "  store %robix.channel { i32 0, i32 0, i32 " + capacityText + ", ptr null }, ptr " + channel + "\n";
            storeValue({"Ptr", storage}, taskField("%robix.channel", channel, 3));
            trackAllocation({name, channel, false, {}, {}, "channel"});
            return;
        }
        if (token == "Mutex" && !functions.count(token) && !locals.count(token) && !allocation(token) &&
            nextLexeme().kind == robix::TokenKind::OpenParenthesis) {
            requireLegacySyntax(token);
            if (writable || !declared.empty() || !taskResult.empty())
                throw robix::DiagnosticFailure(error("Lock001", "Invalid mutex binding", "use an inferred immutable Var"));
            advance(); expect("("); expect(")");
            expect(terminator);
            const auto address = reserveEntry("i32", 4);
            instructions += "  store i32 0, ptr " + address + ", align 4\n";
            trackAllocation({name, address, false, {}, {}, "mutex"});
            return;
        }
        if (!taskResult.empty() || (!asyncFunctions.empty() && !token.empty() && rx_ident_start(token.front()) &&
                                    !locals.count(token) && !allocation(token))) {
            const auto start = parserPosition();
            const auto spelling = token;
            advance();
            const auto callee = referenceName(spelling);
            if (asyncFunctions.count(callee) && token == "(") {
                const auto& signature = functions.at(callee);
                if (writable || !declared.empty() || (!taskResult.empty() && taskResult != signature.result))
                    throw robix::DiagnosticFailure(error("Async003", "Invalid task binding",
                        "use an immutable Var with the inferred type or matching Task<" + signature.result + ">"));
                createTask(callee, name);
                expect(terminator);
                return;
            }
            restorePosition(start);
        }
        if (!taskResult.empty())
            throw robix::DiagnosticFailure(error("Async003", "Task binding requires an Async call", name));
        if (allocationInitializer(token)) {
            const auto operation = token;
            if (writable || (!declared.empty() && declared != "$OwnedCell"))
                throw std::runtime_error("allocation bindings require an inferred immutable Var");
            const auto origin = sourceSpan();
            initializeAllocation(name, alignment);
            auto* item = allocation(name);
            if (declared == "$OwnedCell" && (!item || item->kind != "cell" || item->manual || item->release != "@free"))
                throw robix::DiagnosticFailure(error("Ownership003", "Invalid owner initializer", "expected an automatically managed standard cell"));
            if (item && item->ownershipTrace.empty()) item->origin = origin;
            expect(terminator);
            if (terminator == ";" && (operation == "Own" || operation == "CloneCell" || operation == "OwnedStack" ||
                operation == "Arena" || operation == "Region" || operation == "Pool" || operation == "Cache" ||
                operation == "Queue") && lastLocalUse(name, declaration) == declaration) {
                auto issue = error("Growth004", "Unused automatic allocation",
                                   "'" + name + "' retains storage until cleanup without being used");
                issue.severity = robix::Severity::Warning;
                issue.span = origin;
                report(issue);
            }
            return;
        }
        const auto nextWord = nextLexeme();
        const bool newBorrow = token == "MutRef" || token == "MutBorrowCell" ||
            (token == "Mut" && source.compare(nextWord.start, nextWord.end - nextWord.start, "Ref") == 0);
        auto initial = declared.empty() || declared == "$OwnedCell" ? concreteValue(value()) : typedValue(declared);
        if (initial.type == "$OwnedCell" || declared == "$OwnedCell") {
            if (writable || initial.type != "$OwnedCell" || !initial.freshOwner)
                throw robix::DiagnosticFailure(error("Ownership003", "Invalid owner initializer", "bind a fresh Owned<Int32> result with Var"));
            expect(terminator);
            trackAllocation({name, initial.operand, false, {}});
            return;
        }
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
            expect(terminator);
            return;
        }
        if (mutableReference(initial) && !newBorrow)
            throw std::runtime_error("mutable references cannot be copied");
        expect(terminator);
        if (!initial.borrowedFrom.empty()) {
            initial.borrowOrigin = declaration;
            initial.lastBorrowUse = lastLocalUse(name, declaration);
        }
        if (!locals.emplace(name, initial).second)
            throw std::runtime_error("duplicate local '" + name + "'");
        if (writable) {
            if (!initial.borrowedFrom.empty())
                throw std::runtime_error("references require immutable bindings");
            if (initial.type == "$Unary")
                throw std::runtime_error("mutable callable values are unsupported");
            const auto slot = reserveEntry(irType(initial.type), alignment ? std::max(alignment, uint64_t{16}) : 0);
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
                const auto projected = asBase(receiver, property->owner, false);
                prior = {member->type, emit("call " + irType(member->type) + " @" + property->owner +
                    "." + selected + "(" + irType(property->owner) + " " + projected + ")")};
            } else prior = loadValue(member->type, address, alignment);
        }
        auto assigned = typedValue(member->type);
        expect(";");
        if (op != "=") assigned = applyCompound(op, prior, assigned);
        storeValue(assigned, address, alignment);
        if (hasClassInvariant(object.type))
            checkClassInvariants(loadValue(object.type, mutableSlots.at(binding)));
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
            applyAttributeBudget(target, budget, true);
        } else if (directive == "MemoryEffect") {
            if (token == "TrustedBounded") {
                advance(); expect(",");
                const auto limit = positiveBudget();
                if (package || !packageScope.empty() || !unsafeExternals.count(name))
                    throw robix::DiagnosticFailure(error("Growth005", "Invalid trusted growth contract",
                        "TrustedBounded requires an application-level Unsafe Extern function"));
                if (!trustedGrowthBounds.emplace(symbol(name), limit).second)
                    throw robix::DiagnosticFailure(error("Growth005", "Duplicate trusted growth contract", name));
            } else {
                expect("NoAllocation");
                if (!functions.count(name) || external.count(name))
                    throw std::runtime_error("memory effect requires a defined Robix function");
                if (!noAllocationContracts.insert(symbol(name)).second)
                    throw std::runtime_error("duplicate memory effect for " + name);
            }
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
        if (contextual("LanguageProfile")) readLanguageProfile();
        while (token == "Import") importPackage();
        if (!activePackage.empty()) packageFragments();
        while (!token.empty()) declaration(package);
    }

    void interruptDeclaration(bool package) {
#if !defined(_M_X64) && !defined(__x86_64__)
        throw std::runtime_error("Interrupt requires an x86-64 target");
#endif
        if (arm64AbiTarget())
            throw std::runtime_error("Interrupt requires an x86-64 target");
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

    bool beginsUnsafeStatement() const {
        const auto next = nextLexeme().kind;
        return next == robix::TokenKind::OpenParenthesis || next == robix::TokenKind::OpenBrace;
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
        report(robix::rawExitWarning(site));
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

    const std::string& hostedOwner() const { return activePackage.empty() ? legacyPackage : activePackage; }

    void markNativeDataAccess(SectionKind kind) {
        if (kind == SectionKind::Writable || kind == SectionKind::Zero)
            instructions += "  ; robix.native.unsynchronized\n";
    }

    bool nativeDataAssignment() {
        const auto data = nativeData.find(token);
        if (data == nativeData.end() || data->second.kind == SectionKind::ReadOnly || locals.count(token)) return false;
        const auto next = nextLexeme();
        return next.kind == robix::TokenKind::Operator &&
            assignmentOperator(source.substr(next.start, next.end - next.start));
    }

    void nativeDataDeclaration(bool package) {
        expect("NativeData");
        const bool exported = token == "Export";
        if (exported) advance();
        const auto mode = identifier();
        const auto name = identifier();
        if (package || readingTestSubject || unavailable(name) ||
            (mode != "ReadOnly" && mode != "Writable" && mode != "ThreadLocal"))
            throw robix::DiagnosticFailure(error("Layout001", "Invalid native data declaration", name));
        if (freestanding && mode == "ThreadLocal")
            throw robix::DiagnosticFailure(error("Layout001", "Thread-local data requires a hosted loader", name));
        expect(":");
        const auto layout = type();
        if (!constantScalar(layout))
            throw robix::DiagnosticFailure(error("Layout001", "Native data requires a scalar type", layout));
        expect("=");
        constantContext = true;
        const auto value = typedValue(layout);
        constantContext = false;
        expect(";");
        if (!instructions.empty() || !literalOperand(value))
            throw robix::DiagnosticFailure(error("Layout001", "Native data requires a constant initializer", name));
        const bool floating = layout == "Float32" || layout == "Float64";
        const bool zero = floating ? constantFloat(value) == 0 && !std::signbit(constantFloat(value)) : value.operand == "0";
        const auto kind = mode == "ReadOnly" ? SectionKind::ReadOnly : mode == "ThreadLocal" ?
            (zero ? SectionKind::ThreadZero : SectionKind::ThreadLocal) : (zero ? SectionKind::Zero : SectionKind::Writable);
        claimNativeSymbol("robix.data." + name);
        nativeData.emplace(name, NativeData{layout, zero ? "zeroinitializer" : value.operand, kind, exported});
    }

    std::string placementSymbol(const std::string& name) const {
        if (nativeData.count(name)) return "robix.data." + name;
        if ((functions.count(name) || interruptHandlers.count(name)) && !external.count(name) &&
            !forwardFunctions.count(name) && !genericFunctions.count(name) && !constantGenerics.count(name) &&
            !compileTimeOnlyFunctions.count(name) && !overloads.count(name)) return symbol(name);
        throw robix::DiagnosticFailure(error("Layout001", "Expected a defined function or native data binding", name));
    }

    static std::optional<SectionKind> conventionalSection(const std::string& name) {
        const auto matches = [&](const std::string& base) {
            return name == base || name.rfind(base + ".", 0) == 0 || name.rfind(base + "$", 0) == 0;
        };
        if (matches(".text")) return SectionKind::Code;
        if (matches(".rodata") || matches(".rdata")) return SectionKind::ReadOnly;
        if (matches(".data")) return SectionKind::Writable;
        if (matches(".bss")) return SectionKind::Zero;
        if (matches(".tdata") || matches(".tls")) return SectionKind::ThreadLocal;
        if (matches(".tbss")) return SectionKind::ThreadZero;
        if (name.rfind(".debug", 0) == 0 || matches(".pdata") || matches(".xdata") ||
            matches(".eh_frame") || matches(".reloc") || matches(".dynamic") || matches(".interp") ||
            matches(".idata") || matches(".edata") || matches(".CRT") ||
            matches(".init_array") || matches(".preinit_array") || matches(".fini_array"))
            return SectionKind::Debug;
        return {};
    }

    void sectionDeclaration(bool package) {
        advance();
        const auto name = identifier();
        if (package) throw std::runtime_error("section placement belongs to the application");
        const auto target = placementSymbol(name);
        expect("=");
        const auto section = token.size() >= 3 && token.front() == '"' ? token.substr(1, token.size() - 2) : "";
        if (section.empty() || section.size() > 255 || section.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos)
            throw robix::DiagnosticFailure(error("Layout001", "Invalid native section name", section));
        advance();
        uint64_t align = 0;
        if (token == "Align") { advance(); align = storageAlignment(); }
        expect(";");
        const auto kindOf = [&](const std::string& sym) {
            return sym.rfind("robix.data.", 0) == 0 ? nativeData.at(sym.substr(11)).kind : SectionKind::Code;
        };
        const auto kind = kindOf(target);
        if (windowsAbiTarget() && (kind == SectionKind::ThreadLocal || kind == SectionKind::ThreadZero) &&
            section != ".tls" && section.rfind(".tls$", 0) != 0)
            throw robix::DiagnosticFailure(error("Layout001", "PE thread-local data requires a .tls section", section));
        const auto expected = conventionalSection(section);
        if (expected && *expected != kind &&
            !(*expected == SectionKind::Writable && kind == SectionKind::Zero) &&
            !(*expected == SectionKind::ThreadLocal && kind == SectionKind::ThreadZero))
            throw robix::DiagnosticFailure(error("Layout001", "Incompatible native section kind", section));
        for (const auto& [other, placement] : sectionPlacements) {
            if (placement.name != section) continue;
            const auto prior = kindOf(other);
            if (prior != kind && !((kind == SectionKind::Zero || kind == SectionKind::Writable) &&
                                   (prior == SectionKind::Zero || prior == SectionKind::Writable)) &&
                                  !((kind == SectionKind::ThreadZero || kind == SectionKind::ThreadLocal) &&
                                   (prior == SectionKind::ThreadZero || prior == SectionKind::ThreadLocal)))
                throw robix::DiagnosticFailure(error("Layout001", "Incompatible section occupants", section));
        }
        if (!sectionPlacements.emplace(target, SectionPlacement{section, align}).second)
            throw robix::DiagnosticFailure(error("Layout001", "Duplicate section placement", name));
    }

    void linkerBoundary(bool package) {
        expect("LinkerBoundary");
        const auto name = identifier();
        expect("=");
        const auto symbolName = token.size() >= 3 && token.front() == '"' ? token.substr(1, token.size() - 2) : "";
        if (package || !freestanding || unavailable(name) || symbolName.empty() ||
            !rx_ident_start(symbolName.front()) || symbolName.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos)
            throw robix::DiagnosticFailure(error("Layout001", "Invalid freestanding linker boundary", name));
        advance();
        expect(";");
        claimNativeSymbol(symbolName);
        linkerBoundaries.emplace(name, symbolName);
        definitions += "@" + symbolName + " = external global i8\n";
    }

    void emitNativeData() {
        for (const auto& [name, data] : nativeData) {
            const auto sym = "robix.data." + name;
            const auto placement = sectionPlacements.find(sym);
            definitions += "@" + sym + " = ";
            if (!data.exported) definitions += "internal ";
            else if (windowsAbiTarget()) definitions += "dllexport ";
            if (data.kind == SectionKind::ThreadLocal || data.kind == SectionKind::ThreadZero)
                definitions += "thread_local ";
            definitions += std::string(data.kind == SectionKind::ReadOnly ? "constant " : "global ") +
                           irType(data.type) + " " + data.initializer;
            if (placement != sectionPlacements.end()) {
                definitions += ", section \"" + placement->second.name + "\"";
                if (placement->second.alignment) definitions += ", align " + std::to_string(placement->second.alignment);
            }
            definitions += "\n";
        }
        if (!retainedSymbols.empty()) {
            const auto layout = "[" + std::to_string(retainedSymbols.size()) + " x ptr]";
            definitions += "@llvm.used = appending global " + layout + " [";
            bool first = true;
            for (const auto& name : retainedSymbols) {
                if (!std::exchange(first, false)) definitions += ", ";
                definitions += "ptr @" + name;
            }
            definitions += "], section \"llvm.metadata\"\n";
        }
    }

    void initializePackage() {
        contextualKeyword("Initialize");
        const auto name = dottedName();
        expect(";");
        if (freestanding || readingTestSubject || !importScope().packages.count(name))
            throw robix::DiagnosticFailure(error("Startup004", "Invalid hosted package activation",
                "select an ordinary imported package by its full name"));
        hostedUnits[hostedOwner()].dependencies.push_back(name);
    }

    void hostedGlobal() {
        contextualKeyword("Global");
        expect("Var");
        const auto name = declarationName(identifier());
        if (freestanding || readingTestSubject || !hostedOwner().empty() || unavailable(name))
            throw robix::DiagnosticFailure(error("Startup002", "Invalid hosted global", name));
        expect(":");
        const auto valueType = type(false, false, true);
        const auto object = classes.find(valueType);
        const bool ownsObject = object != classes.end() && object->second.destructor;
        if (!ownsObject && !integerWidth(valueType) && valueType != "Bool" && valueType != "Char" &&
            valueType != "Float32" && valueType != "Float64")
            throw robix::DiagnosticFailure(error("Startup002", "Invalid hosted global type", valueType));
        expect("=");
        const auto initial = ownsObject ? concreteValue(value(valueType), valueType) : typedValue(valueType);
        if (ownsObject && (initial.type != valueType || !initial.freshOwner))
            throw robix::DiagnosticFailure(error("Shutdown002", "Global object requires a fresh owner", name));
        expect(";");
        const auto storage = "@robix.global." + name;
        const auto initializer = "robix.global.init." + name;
        const auto destructor = ownsObject ? "robix.global.drop." + name : "";
        const auto lifetime = "@robix.global.live." + name;
        const auto layout = irType(valueType);
        storeValue(initial, storage);
        if (ownsObject) instructions += "  store i1 true, ptr " + lifetime + "\n";
        cleanup();
        definitions += storage + " = internal global " + layout + " zeroinitializer\n" +
                       "define internal void @" + initializer + "() {\n" + entryStorage + instructions.lower() +
                       "  ret void\n}\n";
        if (ownsObject)
            definitions += lifetime + " = internal global i1 false\n"
                           "define internal void @" + destructor + "() {\n"
                           "  store i1 false, ptr " + lifetime + "\n"
                           "  call void @" + valueType + ".$unwind(ptr " + storage + ")\n  ret void\n}\n";
        instructions.clear();
        entryStorage.clear();
        allocations.clear();
        hostedGlobals.emplace(name, valueType);
        hostedUnits[hostedOwner()].globals.push_back({initializer, layout, destructor});
    }

    void collectHostedLifecycle(const std::string& owner, std::set<std::string>& visited,
                                std::vector<std::string>& initializers, std::vector<std::string>& finalizers,
                                const MemoryGrowth& storage) {
        const auto unit = hostedUnits.find(owner);
        if (unit == hostedUnits.end() || !visited.insert(owner).second) return;
        for (const auto& dependency : unit->second.dependencies)
            collectHostedLifecycle(dependency, visited, initializers, finalizers, storage);
        for (const auto& item : unit->second.globals) {
            startupBytes += storage.storageSize(item.layout);
            initializers.push_back(item.function);
            if (!item.destructor.empty()) {
                finalizers.push_back(item.destructor);
                ++startupBytes;
            }
        }
        initializers.insert(initializers.end(), unit->second.constructors.begin(), unit->second.constructors.end());
        finalizers.insert(finalizers.end(), unit->second.shutdown.begin(), unit->second.shutdown.end());
    }

    void emitHostedEntry() {
        const auto entryResult = !classEntry.empty() ? classEntryResult :
            functions.count("Main") ? functions.at("Main").result : "";
        const bool typedMain = exitCodeType(entryResult);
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
        if (freestanding || (classEntry.empty() && !functions.count("Main"))) return;
        const bool hasArguments = !classEntry.empty() ? classEntryTakesArguments :
            functions.count("Main") && takesEntryArguments(functions.at("Main"));
        const auto target = classEntry.empty() ? "Robix.Main" : classEntry;
        const std::string header = "define i32 @main(i32 %argc, ptr %argv) {\n";
        const std::string setup = hasArguments ?
            "  %hasCount = icmp sgt i32 %argc, 0\n"
            "  %hasList = icmp ne ptr %argv, null\n"
            "  %hasExecutable = and i1 %hasCount, %hasList\n"
            "  %remaining = sub i32 %argc, 1\n"
            "  %count = select i1 %hasExecutable, i32 %remaining, i32 0\n"
            "  %skip = zext i1 %hasExecutable to i32\n"
            "  %list = getelementptr ptr, ptr %argv, i32 %skip\n"
            "  %counted = insertvalue %robix.arguments poison, i32 %count, 0\n"
            "  %arguments = insertvalue %robix.arguments %counted, ptr %list, 1\n" : "";
        const std::string args = hasArguments ? "%robix.arguments %arguments" : "";
        std::vector<std::string> initializers, finalizers;
        unsigned streams = 0;
        if (hostedServices || !hostedUnits.empty()) {
            const MemoryGrowth calls(definitions, {});
            std::set<std::string> initialized;
            collectHostedLifecycle({}, initialized, initializers, finalizers, calls);
            auto roots = initializers;
            roots.insert(roots.end(), finalizers.begin(), finalizers.end());
            roots.push_back(target);
            if ((hostedServices & StandardInput) && calls.mayReach(roots, "rx_RobixReadStandardCharacter"))
                streams |= StandardInput;
            if ((hostedServices & StandardOutput) && calls.mayReach(roots, "rx_RobixWriteStandardText"))
                streams |= StandardOutput;
            if ((hostedServices & Environment) && calls.mayReach(roots, "rx_RobixEnvironmentValue"))
                definitions += "; robix.hosted.environment\n";
        }
        std::string shutdown;
        for (auto finalizer = finalizers.rbegin(); finalizer != finalizers.rend(); ++finalizer)
            shutdown += "  call void @" + *finalizer + "()\n";
        startupCalls = initializers.size();
        std::string startup;
        if (streams) {
            definitions += "declare i32 @rx_RobixHostedStart(i32)\n; robix.hosted.streams " + std::to_string(streams) + "\n";
            startup = "  %startup = call i32 @rx_RobixHostedStart(i32 " + std::to_string(streams) + ")\n"
                      "  %ready = icmp eq i32 %startup, 0\n"
                      "  br i1 %ready, label %readyToRun, label %startupFailed\n"
                      "startupFailed:\n  ret i32 %startup\nreadyToRun:\n";
        }
        for (const auto& initializer : initializers)
            startup += "  call void @" + initializer + "()\n";
        if (!typedMain) {
            definitions += header + setup + startup + "  %status = call i32 @" + target + "(" + args + ")\n" +
                           shutdown + "  ret i32 %status\n}\n";
            return;
        }
        const auto settings = "i32 " + std::to_string(exitSettings);
        definitions += "declare void @rx_RobixExitStart(i32)\n"
                       "declare void @rx_RobixExit(i32, ptr, ptr, i32)\n" + header + setup +
                       "  call void @rx_RobixExitStart(" + settings + ")\n"
                       + startup + "  %status = call ptr @" + target + "(" + args + ")\n" +
                       "  %code = load i32, ptr %status\n"
                       "  %nameSlot = getelementptr %robix.exit, ptr %status, i32 0, i32 1\n"
                       "  %messageSlot = getelementptr %robix.exit, ptr %status, i32 0, i32 2\n"
                       "  %name = load ptr, ptr %nameSlot\n"
                       "  %message = load ptr, ptr %messageSlot\n"
                       + shutdown + "  call void @rx_RobixExit(i32 %code, ptr %name, ptr %message, " + settings + ")\n"
                       "  ret i32 %code\n}\n";
        definitions += "; robix.exit.settings " + std::to_string(exitSettings) + "\n";
    }

    void emitTerminationHandler() {
        if (!terminationUsed && terminationHandler.empty() && panicHandler.empty() && memoryFailureHandler.empty()) return;
        const auto verify = [&](const std::string& name, const char* directive) {
            if (name.empty()) return;
            const auto found = functions.find(name);
            if (found == functions.end() || external.count(name) ||
                found->second.parameters != std::vector<std::string>{"Int32"} ||
                found->second.result != "Void" || !found->second.thrown.empty() || overloads.count(name) ||
                genericFunctions.count(name) || constantGenerics.count(name))
                throw std::runtime_error(std::string(directive) + " requires a nonthrowing Robix Function(Int32): Void");
        };
        verify(terminationHandler, "TerminationHandler");
        verify(panicHandler, "PanicHandler");
        verify(memoryFailureHandler, "MemoryFailureHandler");
        if (llvmIntrinsics.insert("@llvm.trap").second) definitions += "declare void @llvm.trap()\n";
        definitions += "define internal void @robix.terminate(i32 %status) noreturn {\n";
        if (!terminationHandler.empty())
            definitions += "  call void @" + symbol(terminationHandler) + "(i32 %status)\n";
        definitions += "  call void @llvm.trap()\n  unreachable\n}\n";
        const auto emitFailure = [&](const char* kind, const std::string& handler, const std::string& status) {
            definitions += std::string("define internal void @robix.abort.") + kind + "() noreturn {\n";
            if (handler.empty()) definitions += "  call void @robix.terminate(i32 " + status + ")\n";
            else definitions += "  call void @" + symbol(handler) + "(i32 " + status + ")\n  call void @llvm.trap()\n";
            definitions += "  unreachable\n}\n";
        };
        emitFailure("memory", memoryFailureHandler, "5");
        emitFailure("panic", panicHandler, "6");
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
        const auto entry = std::filesystem::u8path(sourcePath);
        const auto parent = entry.parent_path().empty() ? std::filesystem::path(".") : entry.parent_path();
        std::set<std::string> read{entry.filename().u8string()};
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

    void enableLanguageDomain(ImportScope& scope, const std::string& name, std::string_view domain,
                              const std::set<std::string>& selection, const robix::SourceSpan& site) {
        using Status = robix::SyntaxStatus;
        std::set<std::string> remaining = selection, aliases;
        for (const auto& entry : robix::languageSyntax) {
            if (entry.domain != domain) continue;
            const auto spelling = std::string(entry.spelling);
            if (!selection.empty() && !remaining.erase(spelling)) continue;
            if (entry.status == Status::Extension) aliases.insert(spelling);
            else scope.languageSyntax.insert(spelling);
        }
        if (!remaining.empty()) {
            auto issue = error("Package013", "Unknown syntax export", name + " does not export syntax " + *remaining.begin());
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (!aliases.empty()) enableSyntax(scope, std::string(robix::languagePackage), aliases, site, true);
    }

    void readLanguageProfile() {
        const auto site = sourceSpan();
        contextualKeyword("LanguageProfile");
        const auto profile = identifier();
        expect(";");
        const auto caller = importOwner();
        auto& scope = imports[caller];
        if (profile == "Compatibility") return;
        if (profile == "Kernel") {
            scope.profile = ImportScope::Profile::Kernel;
            return;
        }
        if (profile != "Standard")
            throw robix::DiagnosticFailure(error("Syntax007", "Unknown language profile", profile));
        scope.profile = ImportScope::Profile::Standard;
        const auto standard = std::string(robix::languagePackage);
        if (caller == standard) return;
        if (!loaded.count(standard)) loadPackage(standard, std::string(robix::languageSyntaxCompatibility), site);
        if (!robix::PackageVersion::satisfies(packageVersions.at(standard), robix::languageSyntaxCompatibility))
            throw robix::DiagnosticFailure(error("Package004", "Incompatible language syntax", standard));
        enableSyntax(scope, standard, {}, site, true);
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
                        if (syntax && rx_reserved_word(token.c_str()) && robix::syntaxRegistration(token)) {
                            selection.insert(token);
                            advance();
                        } else selection.insert(syntax ? identifier() : dottedName());
                        if (token != ",") break;
                        advance();
                    }
                    expect("}");
                }
                break;
            }
            if (syntax && rx_reserved_word(token.c_str()) && !robix::syntaxDomain(name + "." + token).empty()) {
                name += "." + token;
                advance();
            } else name += "." + identifier();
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

        const auto domain = syntax ? robix::syntaxDomain(name) : std::string_view{};
        const auto owner = domain.empty() ? name : std::string(robix::languagePackage);
        const auto caller = importOwner();
        if (robix::officialNamespace(caller) && !robix::officialNamespace(owner))
            reject("Package010", "Invalid built-in dependency", "built-in packages may import only other built-in packages");
        if (owner == activePackage || loading.count(owner)) {
            std::string cycle;
            for (const auto& entry : importStack) cycle += entry + " -> ";
            reject("Package014", "Cyclic package import", "cyclic import: " + cycle + owner);
        }
        if (!loaded.count(owner)) loadPackage(owner, requested, site);
        if (!requested.empty() && !robix::PackageVersion::satisfies(packageVersions.at(owner), requested))
            reject("Package004", "Incompatible package version", name + " does not satisfy " + requested);
        if (owner == robix::languagePackage && (syntax || importScope().profile == ImportScope::Profile::Compatibility) &&
            !robix::PackageVersion::satisfies(packageVersions.at(owner), robix::languageSyntaxCompatibility))
            reject("Package004", "Incompatible language syntax", owner + " does not satisfy " +
                   std::string(robix::languageSyntaxCompatibility));

        auto& scope = imports[caller];
        if (syntax) {
            if (!domain.empty()) enableLanguageDomain(scope, name, domain, selection, site);
            else if (name == robix::languagePackage) {
                auto aliases = selection;
                if (!selection.empty()) {
                    for (const auto& spelling : selection) {
                        const auto* entry = robix::syntaxRegistration(spelling);
                        if (entry && entry->status != robix::SyntaxStatus::Extension) {
                            scope.languageSyntax.insert(spelling);
                            aliases.erase(spelling);
                        }
                    }
                } else {
                    for (const auto& entry : robix::languageSyntax)
                        if (entry.status != robix::SyntaxStatus::Extension)
                            scope.languageSyntax.insert(std::string(entry.spelling));
                }
                if (selection.empty() || !aliases.empty()) enableSyntax(scope, name, aliases, site, true);
            } else enableSyntax(scope, name, selection, site, true);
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
            if (scope.profile == ImportScope::Profile::Compatibility) enableSyntax(scope, name, {}, site, false);
        }
    }

    template<class Parse>
    void readPackageSource(const std::filesystem::path& path, Parse parse) {
        constexpr size_t limit = 1024 * 1024;
        if (std::filesystem::file_size(path) > limit)
            throw std::runtime_error("package source exceeds one MiB: " + path.u8string());
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open package source " + path.u8string());
        verifiedSources.insert(path.generic_u8string());
        auto savedSource = std::move(source);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        auto savedPath = std::move(sourcePath);
        sourcePath = path.u8string();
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
        const auto found = robix::officialNamespace(name) ? robix::findBuiltinPackage(standardPackages, name) :
                                                           robix::findPackage(packageRoot, name);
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
        requireLegacySyntax("Extension");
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

    std::vector<GrammarElement> grammarElements(std::set<std::string>& captured, size_t& count, size_t depth) {
        if (depth == 8)
            throw robix::DiagnosticFailure(error("Pattern001", "Grammar pattern grouping limit", "use at most seven nested groups"));
        std::vector<GrammarElement> elements;
        for (;;) {
            if (++count > 64)
                throw robix::DiagnosticFailure(error("Pattern001", "Grammar pattern exceeds 64 elements", "simplify the pattern"));
            GrammarElement element;
            if (token == "Optional" || token == "Repeat") {
                element.quantifier = token == "Optional" ? GrammarElement::Quantifier::Optional : GrammarElement::Quantifier::Repeat;
                advance(); expect("(");
                element.group = grammarElements(captured, count, depth + 1);
                expect(")");
                if (element.group.front().literal.empty())
                    throw robix::DiagnosticFailure(error("Pattern003", "Grammar group must start with a literal token",
                        "the first token determines whether the group matches"));
            } else if (token == "Capture") {
                advance();
                element.capture = identifier();
                if (!captured.insert(element.capture).second)
                    throw robix::DiagnosticFailure(error("Pattern002", "Duplicate grammar capture", element.capture));
                expect(":");
                if (token == "Identifier") {
                    element.type = token;
                    advance();
                } else {
                    element.type = type();
                    if (!constantScalar(element.type))
                        throw robix::DiagnosticFailure(error("Pattern002", "Unsupported grammar capture type", element.type));
                }
            } else {
                if (token.empty() || token.front() != '"')
                    throw robix::DiagnosticFailure(error("Pattern001", "Expected pattern token", "use a quoted source token"));
                element.literal = decodedLiteral(token);
                const auto classified = robix::lex(element.literal, 0);
                if (classified.end != element.literal.size() || classified.trivia() ||
                    classified.kind == robix::TokenKind::Invalid || element.literal.empty())
                    throw robix::DiagnosticFailure(error("Pattern001", "Invalid quoted pattern token", element.literal));
                advance();
            }
            elements.push_back(std::move(element));
            if (token != ",") break;
            advance();
        }
        for (size_t index = 0; index < elements.size(); ++index) {
            const auto& element = elements[index];
            if (!element.group.empty() && index + 1 < elements.size()) {
                const auto& next = elements[index + 1];
                if ((!next.literal.empty() && next.literal == element.group.front().literal) ||
                    (!next.group.empty() && next.group.front().literal == element.group.front().literal))
                    throw robix::DiagnosticFailure(error("Pattern003", "Ambiguous optional or repeated group",
                        element.group.front().literal));
            }
            if (element.capture.empty() || element.type == "Identifier") continue;
            static const std::set<std::string> separators{",", ")", "]", "}", ";"};
            if (index + 1 == elements.size() || !separators.count(elements[index + 1].literal))
                throw robix::DiagnosticFailure(error("Pattern002", "Scalar grammar capture needs a delimiter", element.capture));
        }
        return elements;
    }

    void grammarPatternDeclaration() {
        const auto site = sourceSpan();
        expect("Pattern");
        requireExtensionContract();
        const auto spelling = identifier();
        checkExtensionName(spelling);
        const auto name = extensionName(spelling);
        expect("=");
        std::set<std::string> captured;
        size_t count = 0;
        auto elements = grammarElements(captured, count, 0);
        expect(";");
        grammarPatterns.emplace(name, GrammarPattern{std::move(elements), site});
    }

    void matchGrammar(const std::vector<GrammarElement>& elements, GrammarCaptures& captures) {
        for (const auto& element : elements) {
            if (!element.group.empty()) {
                for (size_t count = 0; token == element.group.front().literal; ++count) {
                    if (count == 64)
                        throw robix::DiagnosticFailure(error("Pattern003", "Grammar group repetition limit", "a group matched more than 64 times"));
                    matchGrammar(element.group, captures);
                    if (element.quantifier == GrammarElement::Quantifier::Optional) break;
                }
            } else if (element.capture.empty()) {
                expect(element.literal);
            } else if (element.type == "Identifier") {
                const auto name = identifier();
                Value value;
                const auto local = locals.find(name);
                if (local != locals.end()) {
                    if (constantScalar(local->second.type) && local->second.borrowedFrom.empty()) {
                        checkBorrow(name);
                        const auto slot = mutableSlots.find(name);
                        value = slot == mutableSlots.end() ? local->second : loadValue(local->second.type, slot->second);
                    }
                } else {
                    const auto cursor = parserPosition();
                    const auto constant = constants.find(referenceName(name));
                    restorePosition(cursor);
                    if (constant != constants.end() && constantScalar(constant->second.type)) value = constant->second;
                }
                captures[element.capture].push_back({std::move(value), name});
            } else {
                captures[element.capture].push_back({typedValue(element.type), {}});
            }
        }
    }

    Value compileQuotedExpression(const QuotedSyntax& quote, const std::string& context, GrammarCaptures captures) {
        const auto caller = parserPosition();
        auto callerSource = std::exchange(source, quote.body);
        auto callerPath = std::exchange(sourcePath, quote.site.file);
        auto callerScope = std::exchange(packageScope, quote.scope);
        auto callerPackage = std::exchange(activePackage, quote.package);
        auto callerLegacy = std::exchange(legacyPackage, {});
        const auto callerLine = std::exchange(sourceLineOffset, quote.site.line - 1);
        const auto callerColumn = std::exchange(sourceColumnOffset, quote.site.endColumn - 1);
        auto callerLocals = std::exchange(locals, {});
        auto callerSlots = std::exchange(mutableSlots, {});
        const auto previous = std::exchange(constantBody, true);
        const auto previousPredicate = std::exchange(contractPredicate, true);
        auto previousCaptures = std::exchange(quotedCaptures, std::optional<GrammarCaptures>{std::move(captures)});
        position = 0;
        advance();
        while (token == "Var") {
            advance();
            const auto name = identifier();
            if (locals.count(name))
                throw robix::DiagnosticFailure(error("Pattern007", "Duplicate generated binding", name));
            expect("=");
            auto value = concreteValue(this->value());
            if (!constantScalar(value.type))
                throw robix::DiagnosticFailure(error("Pattern007", "Generated binding requires a scalar value", name));
            expect(";");
            locals.emplace(name, std::move(value));
        }
        const auto result = concreteValue(value(context), context);
        expect("");
        if (!constantScalar(result.type))
            throw robix::DiagnosticFailure(error("Pattern005", "Quote must produce a scalar expression", result.type));
        quotedCaptures = std::move(previousCaptures);
        contractPredicate = previousPredicate;
        constantBody = previous;
        locals = std::move(callerLocals);
        mutableSlots = std::move(callerSlots);
        source = std::move(callerSource);
        sourcePath = std::move(callerPath);
        packageScope = std::move(callerScope);
        activePackage = std::move(callerPackage);
        legacyPackage = std::move(callerLegacy);
        sourceLineOffset = callerLine;
        sourceColumnOffset = callerColumn;
        restorePosition(caller);
        return result;
    }

    Value expandGrammar(const GrammarExpansion& expansion, const std::string& context) {
        const auto& pattern = grammarPatterns.at(expansion.pattern);
        advance();
        GrammarCaptures captures;
        try {
            matchGrammar(pattern.elements, captures);
        } catch (robix::DiagnosticFailure& failure) {
            failure.detail.related.push_back({"Grammar pattern declared here", pattern.site});
            throw;
        }
        if (expansion.quote) return compileQuotedExpression(*expansion.quote, context, std::move(captures));
        std::vector<Value> arguments;
        for (const auto& name : expansion.arguments) arguments.push_back(captures.at(name).front().value);
        const auto& result = functions.at(expansion.transformer).result;
        return {result, emit("call " + irType(result) + " @" + symbol(expansion.transformer) + "(" + methodOperands(arguments) + ")")};
    }

    void grammarExpansionDeclaration() {
        const auto site = sourceSpan();
        expect("Expand");
        requireExtensionContract();
        const auto spelling = identifier();
        checkExtensionName(spelling);
        const auto name = extensionName(spelling);
        expect("=");
        const auto pattern = extensionName(identifier());
        if (!grammarPatterns.count(pattern))
            throw robix::DiagnosticFailure(error("Pattern004", "Unknown expansion pattern", pattern));
        expect("=>");
        if (token == "Quote") {
            requireLegacySyntax(token);
            advance();
            const auto origin = sourceSpan();
            const auto start = position;
            expect("{");
            size_t depth = 1;
            while (!token.empty() && !(token == "}" && depth == 1)) {
                if (token == "{") ++depth;
                else if (token == "}") --depth;
                advance();
            }
            auto body = source.substr(start, tokenStart - start);
            expect("}"); expect(";");
            if (body.size() > 4096)
                throw robix::DiagnosticFailure(error("Pattern005", "Quote exceeds 4096 source bytes", name));
            auto quote = std::make_unique<const QuotedSyntax>(QuotedSyntax{std::move(body), packageScope, activePackage, origin});
            GrammarExpansion expansion{pattern, {}, {}, std::move(quote)};
            grammarExpansions.emplace(name, std::move(expansion));
            syntaxOrigins.emplace(name, site);
            extensionOwners.emplace(name, activePackage);
            return;
        }
        const auto target = referenceName(identifier());
        expect(";");
        const auto found = functions.find(target);
        if (found == functions.end() || owningPackage(target) != activePackage || external.count(target) ||
            forwardFunctions.count(target) || asyncFunctions.count(target) || unsafeFunctions.count(target) ||
            genericFunctions.count(target) || constantGenerics.count(target) || compileTimeOnlyFunctions.count(target) ||
            infixFunctions.count(target))
            throw robix::DiagnosticFailure(error("Pattern004", "Invalid grammar transformer", target));
        const auto& signature = found->second;
        verifyExtensionFunction(target, signature);
        auto expansion = GrammarExpansion{pattern, target, {}};
        std::vector<std::string> types;
        for (const auto& element : grammarPatterns.at(pattern).elements) {
            if (element.capture.empty()) continue;
            expansion.arguments.push_back(element.capture);
            types.push_back(element.type);
        }
        if (signature.parameters != types || signature.variadic)
            throw robix::DiagnosticFailure(error("Pattern004", "Transformer signature does not match required captures", target));
        grammarExpansions.emplace(name, std::move(expansion));
        syntaxOrigins.emplace(name, site);
        extensionOwners.emplace(name, activePackage);
    }

    void visiblePackageDeclaration() {
        const std::string visibility = contextual("Private") ? "Private" : contextual("Internal") ? "Internal" :
                                       contextual("Protected") ? "Protected" : "Public";
        if (activePackage.empty())
            throw robix::DiagnosticFailure(error("Modifier002", "Invalid visibility modifier", visibility + " requires a managed package declaration"));
        if (visibility == "Protected")
            throw robix::DiagnosticFailure(error("Modifier002", "Invalid visibility modifier", "Protected requires a class member"));
        contextualKeyword(visibility);
        for (const auto& candidate : {"Public", "Private", "Internal", "Protected"})
            if (contextual(candidate))
                throw robix::DiagnosticFailure(error(visibility == candidate ? "Modifier001" : "Modifier002",
                    "Invalid visibility modifier", token));
        if (token != "Function" && token != "Const" && token != "Class" && token != "Struct" &&
            token != "Enum" && token != "Flags" && token != "Record" && token != "Union" && token != "Interface" && token != "Type" && token != "Abstract" &&
            token != "Sealed" && token != "Packed")
            throw robix::DiagnosticFailure(error("Modifier002", "Invalid visibility modifier", "visibility requires a value or type declaration"));
        const auto kind = token;
        const auto start = tokenStart, end = position;
        advance();
        if (kind == "Const" && token == "Function") advance();
        if ((kind == "Abstract" || kind == "Sealed") && token == "Class") advance();
        if (kind == "Packed" && token == "Struct") advance();
        if (kind == "Flags" && token == "Enum") advance();
        if (visibility != "Public") privateNames.insert(declarationName(identifier()));
        token = kind;
        tokenStart = start;
        position = end;
        declaration(true);
    }

    void applyAttributeBudget(const std::string& name, uint64_t limit, bool explicitBudget) {
        if (explicitBudget && !explicitMemoryBudgets.insert(name).second)
            throw robix::DiagnosticFailure(error("Attribute005", "Conflicting memory budget declarations", name));
        const auto [budget, inserted] = localMemoryBudgets.emplace(name, limit);
        if (!inserted) budget->second = std::min(budget->second, limit);
    }

    void appendAttribute(AppliedAttribute applied, const robix::SourceSpan& site) {
        if (std::any_of(appliedAttributes.begin(), appliedAttributes.end(),
                [&](const AppliedAttribute& previous) { return previous.name == applied.name; })) {
            auto issue = error("Attribute005", "Duplicate declaration attribute", applied.name);
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
        appliedAttributes.push_back(std::move(applied));
    }

    void checkAttributeTarget(const AppliedAttribute& attribute, const std::string& target) {
        if (!attributeClasses.at(attribute.name).targets.count(target))
            throw robix::DiagnosticFailure(error("Attribute002", "Invalid attribute target", attribute.name + " cannot annotate " + target));
    }

    static std::string metadataString(const std::string& value) {
        constexpr char digits[] = "0123456789ABCDEF";
        std::string encoded = "!\"";
        for (const unsigned char ch : value) {
            if (ch >= 32 && ch < 127 && ch != '"' && ch != '\\') {
                encoded += static_cast<char>(ch);
            } else {
                encoded += '\\';
                encoded += digits[ch >> 4];
                encoded += digits[ch & 15];
            }
        }
        return encoded + "\"";
    }

    void retainAttributeMetadata(const AppliedAttribute& attribute, const std::string& kind, const std::string& declaration) {
        std::string entry = "!{" + metadataString(kind) + ", " + metadataString(declaration) + ", " +
            metadataString(attribute.name);
        const auto& fields = attributeClasses.at(attribute.name).fields;
        for (size_t index = 0; index < fields.size(); ++index) {
            const auto& argument = attribute.arguments[index];
            entry += ", " + metadataString(fields[index].first) + ", " + metadataString(argument.type) + ", " +
                     metadataString(argument.operand);
        }
        attributeMetadata.push_back(entry + "}");
    }

    void emitAttributeMetadata() {
        if (attributeMetadata.empty()) return;
        std::string index = "!robix.attributes = !{";
        for (size_t item = 0; item < attributeMetadata.size(); ++item) {
            const auto reference = "!" + std::to_string(item);
            if (item) index += ", ";
            index += reference;
            definitions += reference + " = " + attributeMetadata[item] + "\n";
        }
        definitions += index + "}\n";
    }

    void attributeClassDeclaration() {
        expect("Attribute"); expect("Class");
        const auto name = declarationName(identifier());
        if (unavailable(name))
            throw robix::DiagnosticFailure(error("Attribute001", "Unavailable attribute class name", name));
        AttributeClass schema;
        expect("(");
        for (;;) {
            if (token != "Function" && token != "Class" && token != "Struct")
                throw robix::DiagnosticFailure(error("Attribute002", "Unknown attribute target", token));
            if (!schema.targets.insert(token).second)
                throw robix::DiagnosticFailure(error("Attribute002", "Duplicate attribute target", token));
            advance();
            if (token != ",") break;
            advance();
        }
        expect(")");
        if (token == "Validates") {
            requireExtensionContract();
            if (schema.targets != std::set<std::string>{"Function"})
                throw robix::DiagnosticFailure(error("Attribute002", "Validator attribute requires a Function target", name));
            advance();
            const auto validator = activePackage + "." + identifier();
            const auto rule = packageValidators.find(validator);
            if (rule == packageValidators.end())
                throw robix::DiagnosticFailure(error("Package009", "Unknown attribute validator", validator));
            schema.validation = rule->second;
        }
        if (token == "Transforms") {
            requireExtensionContract();
            if (activePackage.empty() || schema.targets != std::set<std::string>{"Function"})
                throw robix::DiagnosticFailure(error("Attribute002", "Transformation requires a managed Function target", name));
            advance();
            const auto transform = identifier();
            if (transform == "Inline") schema.transform = " alwaysinline";
            else if (transform == "NoInline") schema.transform = " noinline";
            else throw robix::DiagnosticFailure(error("Attribute006", "Unknown function transformation", transform));
        }
        if (token == "Intrinsic") {
            requireExtensionContract();
            if (activePackage.empty() || !packageExtensions.at(activePackage).privileged)
                throw robix::DiagnosticFailure(error("Attribute007", "Intrinsic attribute requires a trusted privileged package", name));
            if (schema.targets != std::set<std::string>{"Function"})
                throw robix::DiagnosticFailure(error("Attribute002", "Intrinsic requires a Function target", name));
            advance();
            const auto operation = identifier();
            if (operation != "UnsignedMinimum")
                throw robix::DiagnosticFailure(error("Attribute007", "Intrinsic operation is unavailable", operation));
            schema.intrinsic = "@llvm.umin.i32";
        }
        expect("{");
        std::set<std::string> fieldNames;
        while (token != "}") {
            expect("Var");
            const auto field = identifier();
            if (!fieldNames.insert(field).second)
                throw robix::DiagnosticFailure(error("Attribute003", "Duplicate attribute field", field));
            expect(":");
            const auto typeName = type();
            if (typeName != "String" && !constantScalar(typeName))
                throw robix::DiagnosticFailure(error("Attribute004", "Unsupported attribute field type", typeName));
            expect(";");
            schema.fields.emplace_back(field, typeName);
        }
        expect("}");
        attributeClasses.emplace(name, std::move(schema));
    }

    Value attributeScalar(const std::string& expected) {
        const auto site = sourceSpan();
        const auto previous = std::exchange(constantContext, true);
        const auto before = instructions.size();
        Value argument;
        try {
            argument = typedValue(expected);
        } catch (robix::DiagnosticFailure& failure) {
            if (failure.detail.code == "Binding004" || failure.detail.code == "Type001" || failure.detail.code == "Unsafe001")
                throw robix::DiagnosticFailure(error("Attribute004", "Attribute argument must be a constant " + expected,
                    failure.detail.message));
            throw;
        }
        constantContext = previous;
        if (!literalOperand(argument) || instructions.size() != before) {
            auto issue = error("Attribute004", "Attribute argument must be a constant " + expected, "evaluation requires runtime code");
            issue.span = site;
            throw robix::DiagnosticFailure(std::move(issue));
        }
        return argument;
    }

    void testDeclaration(bool package) {
        requireLegacySyntax(token);
        const auto filename = std::filesystem::u8path(sourcePath).filename().u8string();
        if (package || readingTestSubject || filename.size() <= 8 || filename.compare(filename.size() - 8, 8, ".test.rx") != 0 ||
            !classEntry.empty() || functions.count("Main") || freestanding)
            throw robix::DiagnosticFailure(error("Test001", "Invalid Test declaration",
                "use Test in a hosted .test.rx source without an explicit entry point"));
        const auto site = sourceSpan();
        expect("Test");
        std::string displayName;
        if (!token.empty() && token.front() == '"') {
            displayName = decodedLiteral(token);
            if (displayName.empty() || displayName.size() > 128 ||
                std::any_of(displayName.begin(), displayName.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }))
                throw robix::DiagnosticFailure(error("Test002", "Invalid test case name", "use a nonempty name of up to 128 bytes"));
            if (!testNames.insert(displayName).second)
                throw robix::DiagnosticFailure(error("Test002", "Duplicate test case name", displayName));
            advance();
        }
        if (testFunctions.size() == 256)
            throw robix::DiagnosticFailure(error("Test001", "Test suite exceeds 256 declarations", filename));
        const auto name = "robix.test.case." + std::to_string(testFunctions.size());
        TestFunction test{name, {}};
        std::string formal;
        if (token == "(") {
            if (displayName.empty())
                throw robix::DiagnosticFailure(error("Test007", "Parameterized test requires a name", filename));
            advance();
            const auto parameter = identifier();
            expect(":");
            const auto annotation = type();
            if (!constantScalar(annotation))
                throw robix::DiagnosticFailure(error("Test007", "Parameterized test requires a scalar input type", annotation));
            expect("In"); expect("[");
            do {
                if (test.invocations.size() == 64)
                    throw robix::DiagnosticFailure(error("Test007", "Parameterized test exceeds 64 inputs", displayName));
                const auto argument = attributeScalar(annotation);
                test.invocations.push_back(irType(annotation) + " " + argument.operand);
                if (token != ",") break;
                advance();
            } while (true);
            expect("]"); expect(")");
            formal = irType(annotation) + " %test.argument";
            locals.emplace(parameter, Value{annotation, "%test.argument"});
        } else {
            test.invocations.emplace_back();
        }
        expect("{");
        activeFunction = name;
        beginTrace(displayName.empty() ? name : "Test " + displayName, site);
        for (const std::string phase : {"Setup", "Teardown", "Input", "Processing"}) {
            if (token != phase) continue;
            advance();
            if (phase == "Teardown") {
                registerCleanupBlock();
                continue;
            }
            expect("{");
            testSection = true;
            if (statements("Int32") || token != "}")
                throw robix::DiagnosticFailure(error("Test003", phase + " block must complete normally", "finish the test after its phases"));
            testSection = false;
            expect("}");
        }
        if (token == "Setup" || token == "Teardown" || token == "Input" || token == "Processing")
            throw robix::DiagnosticFailure(error("Test003", "Test blocks are repeated or out of order", token));
        if (token == "Expect") {
            requireLegacySyntax(token);
            advance(); expect("{");
            if (token == "}")
                throw robix::DiagnosticFailure(error("Test004", "Expect requires an assertion", "write a Bool expression followed by ';'"));
            while (token != "}") {
                const auto assertion = sourceSpan();
                Value condition;
                if (token == "Error" && nextLexeme().kind == robix::TokenKind::OpenParenthesis)
                    condition = expectedRecoverableError();
                else if (token == "Exception" && nextLexeme().kind == robix::TokenKind::OpenParenthesis)
                    condition = expectedException();
                else condition = typedValue("Bool");
                expect(";");
                const auto id = std::to_string(nextRegister++);
                const auto passed = "expectPassed" + id, failed = "expectFailed" + id;
                instructions.append(robix::ir::ConditionalBranch{condition.operand, passed, failed});
                instructions += failed + ":\n";
                runtimeFailure("TestExpectationFailed", assertion);
                emitReturn({"Int32", "1"});
                instructions += passed + ":\n";
            }
            expect("}");
            if (token != "}")
                throw robix::DiagnosticFailure(error("Test003", "Expect is the final test block", token));
            emitReturn({"Int32", "0"});
        } else if (!statements("Int32") && !terminateWithError()) {
            if (token == "}") emitReturn({"Int32", "0"});
            else returnStatement("Int32");
        }
        expect("}");
        definitions += "define internal i32 @" + name + "(" + formal + ") {\n" + entryStorage + instructions.lower() + "}\n";
        testFunctions.push_back(std::move(test));
        instructions.clear();
        entryStorage.clear();
        allocations.clear();
        locals.clear();
        mutableSlots.clear();
        activeFunction.clear();
        traceFrame.clear();
    }

    Value expectedRecoverableError() {
        expect("Error"); expect("(");
        const auto outcome = concreteValue(value());
        const auto found = classes.find(outcome.type);
        if (found == classes.end() || !found->second.recoverableResult)
            throw robix::DiagnosticFailure(error("Test005", "Error assertion requires a Recoverable result", outcome.type));
        const auto& fields = found->second.fields;
        expect(",");
        const auto wanted = typedValue(fields.back().type);
        expect(")");
        const auto layout = irType(outcome.type);
        const auto succeeded = emit("extractvalue " + layout + " " + outcome.operand + ", 0");
        const auto failure = emit("extractvalue " + layout + " " + outcome.operand + ", " + std::to_string(fields.size() - 1));
        const auto equal = equalValues({wanted.type, failure}, wanted);
        return {"Bool", emit("select i1 " + succeeded + ", i1 false, i1 " + equal.operand)};
    }

    Value expectedException() {
        expect("Exception"); expect("(");
        const auto wanted = concreteValue(value());
        expect(")");
        if (!exceptionType(wanted.type) || wanted.freshOwner)
            throw robix::DiagnosticFailure(error("Test006", "Invalid expected exception value", wanted.type));
        const auto slot = reserveEntry(irType(wanted.type));
        const auto matched = reserveEntry("i1");
        storeValue({"Bool", "false"}, matched);
        const auto id = std::to_string(nextRegister++);
        const auto caught = "expectedException" + id, join = "exceptionChecked" + id;
        catchTargets.push_back({wanted.type, slot, caught, allocations.size()});
        const auto previous = std::exchange(checkingExceptionAssertion, true);
        const auto terminated = scopedBlock("Int32");
        checkingExceptionAssertion = previous;
        catchTargets.pop_back();
        if (!terminated) instructions += "  br label %" + join + "\n";
        instructions += caught + ":\n";
        storeValue(equalValues(loadValue(wanted.type, slot), wanted), matched);
        instructions += "  br label %" + join + "\n" + join + ":\n";
        return loadValue("Bool", matched);
    }

    void emitTestEntry() {
        if (testFunctions.empty()) return;
        definitions += "define i32 @main() {\n  br label %test0\n";
        size_t index = 0;
        for (const auto& test : testFunctions) for (const auto& arguments : test.invocations) {
            const auto number = std::to_string(index++);
            definitions += "test" + number + ":\n  %status" + number + " = call i32 @" + test.name + "(" + arguments + ")\n"
                           "  %okay" + number + " = icmp eq i32 %status" + number + ", 0\n"
                           "  br i1 %okay" + number + ", label %test" + std::to_string(index) +
                           ", label %failed" + number + "\nfailed" + number + ":\n  ret i32 %status" + number + "\n";
        }
        definitions += "test" + std::to_string(index) + ":\n  ret i32 0\n}\n";
    }

    void declaration(bool package) {
        if (contextual("Initialize") && nextLexeme().kind == robix::TokenKind::Identifier) return initializePackage();
        if (contextual("Global") && nextLexeme().end - nextLexeme().start == 3 &&
            source.compare(nextLexeme().start, 3, "Var") == 0) return hostedGlobal();
        if (token == "Import" || token == "Source" || contextual("LanguageProfile"))
            throw robix::DiagnosticFailure(error("Package010", "Misplaced package directive",
                                                "put imports before source directives and declarations at the start of the entry file"));
        if (contextual("Public") || contextual("Private") || contextual("Protected") || contextual("Internal"))
            return visiblePackageDeclaration();
        if (contextual("Partial") && (nextLexeme().kind == robix::TokenKind::ReservedKeyword))
            throw robix::DiagnosticFailure(error("Modifier005", "Partial declaration is unavailable", "declare the complete type in one body"));
        const auto extension = declarationSyntax.find(syntaxKey(token));
        if (extension != declarationSyntax.end())
            return expandSyntax(extension->first, extension->second, [&] { declaration(package); });
        requireLegacySyntax(token);
        if (token == "Test") {
            testDeclaration(package);
            return;
        }
        if (token == "@") {
            const auto next = nextLexeme();
            const auto first = source.substr(next.start, next.end - next.start);
            if (first == "Naked" || first == "CustomPrologue")
                throw robix::DiagnosticFailure(error("Assembly004", "Custom function frame is unavailable",
                    "use a separately assembled native unit with an explicit assembly contract"));
            if (first == "Export" || first == "Internal" || first == "Weak" || first == "Hidden" ||
                first == "LibraryInit" || first == "LibraryShutdown" || first == "Startup" || first == "Shutdown") {
                advance();
                const auto kind = identifier();
                if (token != "Function" || (kind == "Export" && package))
                    throw robix::DiagnosticFailure(error("Native004", "Native attribute requires an ordinary function", kind));
                const auto hook = kind == "LibraryInit" ? LibraryHook::Init :
                                  kind == "LibraryShutdown" ? LibraryHook::Shutdown :
                                  kind == "Startup" ? LibraryHook::Startup :
                                  kind == "Shutdown" ? LibraryHook::HostedShutdown : LibraryHook::None;
                const auto linkage = kind == "Internal" || hook != LibraryHook::None ? NativeLinkage::Internal : kind == "Weak" ? NativeLinkage::Weak :
                                     kind == "Hidden" ? NativeLinkage::Hidden : NativeLinkage::Default;
                const auto exported = kind == "Export" ? std::optional<std::string>{std::string{}} : std::nullopt;
                functionDeclaration(package, false, false, false, false, false, false, false, false,
                                    {}, {}, false, linkage, exported, hook);
                return;
            }
            if (first == "NativeLibrary" || first == "ExternalName" || first == "CallingConvention") {
                std::map<std::string, std::string> attributes;
                while (token == "@") {
                    advance();
                    const auto kind = identifier();
                    if ((kind != "NativeLibrary" && kind != "ExternalName" && kind != "CallingConvention") || attributes.count(kind))
                        throw robix::DiagnosticFailure(error("Attribute005", "Invalid or duplicate native attribute", kind));
                    expect("(");
                    if (kind == "CallingConvention") {
                        if (!nativeConvention(token))
                            throw robix::DiagnosticFailure(error("Native003", "Unknown calling convention", token));
                        attributes.emplace(kind, token);
                    } else {
                        if (token.empty() || token.front() != '"')
                            throw robix::DiagnosticFailure(error("Native001", "Native attribute requires a string literal", kind));
                        attributes.emplace(kind, decodedLiteral(token));
                    }
                    advance(); expect(")");
                }
                const bool unsafe = token == "Unsafe";
                if (unsafe) advance();
                const auto name = attributes.find("ExternalName");
                if (name != attributes.end() && !robix::nativeSymbol::foreignName(name->second))
                    throw robix::DiagnosticFailure(error("Native002", "Invalid external symbol spelling", name->second));
                if (!package && !unsafe && token == "Function" && name != attributes.end() && attributes.size() == 1) {
                    functionDeclaration(false, false, false, false, false, false, false, false, false,
                                        {}, {}, false, NativeLinkage::Default, name->second);
                    return;
                }
                if (package || (readingSourceFile && attributes.count("NativeLibrary")) || token != "Extern")
                    throw robix::DiagnosticFailure(error("Attribute002", "Native attributes require an application Extern declaration", first));
                if (const auto library = attributes.find("NativeLibrary"); library != attributes.end()) {
                    const auto& name = library->second;
                    const auto file = std::filesystem::path(name);
                    if (freestanding || name.empty() || !std::isalnum(static_cast<unsigned char>(name.front())) ||
                        name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") != std::string::npos ||
                        (file.extension() != ".lib" && file.extension() != ".a"))
                        throw robix::DiagnosticFailure(error("Native001", "Invalid native archive name", "use the basename of a hosted .a or .lib file"));
                    if (robix::findNativeArchive(std::filesystem::u8path(sourcePath), file,
                        abiTarget.empty() ? robix::hostFolder() : abiTarget, nativeLibraryDirectories).empty())
                        throw robix::DiagnosticFailure(error("Native001", "Native archive is unavailable", name));
                    if (nativeLibraries.insert(name).second) nativeLibraryOrder.push_back(name);
                }
                const auto convention = attributes.find("CallingConvention");
                advance();
                functionDeclaration(false, false, true, false, unsafe, false, false, false, false,
                                    name == attributes.end() ? std::string{} : name->second,
                                    convention == attributes.end() ? std::string{} : convention->second);
                return;
            }
        }
        if (token == "Attribute") {
            const auto next = nextLexeme();
            if (next.end - next.start == 5 && source.compare(next.start, 5, "Class") == 0) {
                attributeClassDeclaration();
                return;
            }
        }
        if (token == "@") {
            const auto site = sourceSpan();
            advance();
            const auto spellingStart = parserPosition();
            const bool budget = token == "MemoryBudget";
            const auto spelling = budget ? token : dottedName();
            if (budget) advance();
            const bool evaluatorBudget = spelling == "CompileTimeBudget";
            if (spelling == "SuppressSafety" || spelling == "Unchecked") {
                auto issue = error("Safety001", "Mandatory safety verification", "mandatory safety verification cannot be suppressed");
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            const auto key = syntaxKey(spelling);
            std::string attribute = key;
            if (attribute.empty() && packageAttributes.count(spelling)) {
                const auto& enabled = importScope().syntax;
                const auto owner = extensionOwners.at(spelling);
                if (owner == activePackage || std::any_of(enabled.begin(), enabled.end(), [&](const auto& entry) {
                        return entry.second == spelling;
                    })) attribute = spelling;
            }
            if (!budget && !evaluatorBudget && !packageAttributes.count(attribute)) {
                const auto end = parserPosition();
                restorePosition(spellingStart);
                attribute = referenceName(identifier());
                restorePosition(end);
                if (!attributeClasses.count(attribute)) {
                    auto issue = error("Attribute001", "Unknown declaration attribute", spelling);
                    issue.span = site;
                    throw robix::DiagnosticFailure(std::move(issue));
                }
            }
            AppliedAttribute applied{budget || evaluatorBudget ? spelling : attribute, {}};
            const auto custom = attributeClasses.find(attribute);
            const auto fields = budget ? std::vector<std::pair<std::string, std::string>>{{"Bytes", "UInt64"}} :
                evaluatorBudget ? std::vector<std::pair<std::string, std::string>>{{"Steps", "UInt64"}, {"Bytes", "UInt64"}} :
                custom != attributeClasses.end() ? custom->second.fields : std::vector<std::pair<std::string, std::string>>{};
            applied.arguments.resize(fields.size());
            if (token == "(") {
                advance();
                bool named = false;
                size_t index = 0;
                while (token != ")") {
                    if (nextLexeme().kind == robix::TokenKind::Colon) {
                        const auto name = identifier();
                        expect(":");
                        const auto field = std::find_if(fields.begin(), fields.end(), [&](const auto& entry) { return entry.first == name; });
                        if (field == fields.end())
                            throw robix::DiagnosticFailure(error("Attribute003", "Unknown named attribute argument", name));
                        index = static_cast<size_t>(std::distance(fields.begin(), field));
                        named = true;
                    } else if (named) {
                        throw robix::DiagnosticFailure(error("Attribute003", "Invalid positional attribute argument",
                            "positional arguments precede named arguments"));
                    }
                    if (index >= fields.size())
                        throw robix::DiagnosticFailure(error("Attribute003", "Too many attribute arguments", spelling));
                    if (!applied.arguments[index].type.empty())
                        throw robix::DiagnosticFailure(error("Attribute003", "Duplicate named attribute argument", fields[index].first));
                    const auto& expected = fields[index].second;
                    Value argument;
                    if (expected == "String") {
                        if (token.empty() || token.front() != '"')
                            throw robix::DiagnosticFailure(error("Attribute004", "Attribute argument requires a string literal", fields[index].first));
                        argument = {"String", decodedLiteral(token)};
                        advance();
                    } else {
                        argument = attributeScalar(expected);
                    }
                    if ((budget || evaluatorBudget) && (argument.operand == "0" || argument.operand.front() == '-'))
                        throw robix::DiagnosticFailure(error("Attribute004", "Budget argument must be positive", fields[index].first));
                    applied.arguments[index++] = std::move(argument);
                    if (token != ",") break;
                    advance();
                    if (token == ")")
                        throw robix::DiagnosticFailure(error("Attribute003", "Missing attribute argument", spelling));
                }
                expect(")");
            }
            if (std::any_of(applied.arguments.begin(), applied.arguments.end(), [](const Value& argument) { return argument.type.empty(); }))
                throw robix::DiagnosticFailure(error("Attribute003", "Missing required attribute argument", spelling));
            const bool function = token == "Function" || token == "Async" ||
                (evaluatorBudget && (token == "CompileTime" ||
                    (token == "Const" && nextLexeme().kind == robix::TokenKind::ReservedKeyword)));
            const bool aggregate = token == "Class" || token == "Struct" || token == "Packed" ||
                token == "Abstract" || token == "Sealed";
            if (!function && !((budget || custom != attributeClasses.end()) && aggregate) && token != "[" && token != "@")
                throw robix::DiagnosticFailure(error("Attribute002", "Invalid attribute target",
                    spelling + (budget ? " requires a function, class, or struct" : " requires a Robix function")));
            appendAttribute(std::move(applied), site);
            return;
        }
        if (token == "StaticAssert") {
            const auto site = sourceSpan();
            advance(); expect("(");
            const auto savedContext = std::exchange(constantContext, true);
            const auto predicate = typedValue("Bool");
            constantContext = savedContext;
            std::string message = "assertion evaluated to False";
            if (token == ",") {
                advance();
                if (token.empty() || token.front() != '"')
                    throw robix::DiagnosticFailure(error("Binding004", "Invalid assertion message", "expected a string literal"));
                message = decodedLiteral(token);
                advance();
            }
            expect(")"); expect(";");
            if (!literalOperand(predicate) || predicate.operand != "1") {
                auto issue = error("Binding004", "Compile-time assertion failed", std::move(message));
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            return;
        }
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
        if (token == "[" && !alignmentAttributeAtCursor()) {
            const auto site = sourceSpan();
            advance();
            const auto attribute = identifier();
            if (attribute == "Naked" || attribute == "CustomPrologue")
                throw robix::DiagnosticFailure(error("Assembly004", "Custom function frame is unavailable",
                    "use a separately assembled native unit with an explicit assembly contract"));
            if (attribute == "SuppressSafety" || attribute == "Unchecked") {
                auto issue = error("Safety001", "Mandatory safety verification",
                                   "mandatory safety verification cannot be suppressed");
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
            expect("]");
            const auto key = syntaxKey(attribute);
            if (packageAttributes.count(key)) {
                if (token != "Function" && token != "Async" && token != "[" && token != "@")
                    throw robix::DiagnosticFailure(error("Attribute002", "Invalid attribute target", attribute + " requires a Robix function"));
                appendAttribute({key, {}}, site);
            } else if (!appliedAttributes.empty() && token != "Function" && token != "Async" && token != "[" && token != "@") {
                const auto aggregate = token == "Class" || token == "Struct" || token == "Packed" ||
                    token == "Abstract" || token == "Sealed";
                if (!aggregate || std::any_of(appliedAttributes.begin(), appliedAttributes.end(),
                        [](const AppliedAttribute& applied) { return applied.name != "MemoryBudget"; }))
                    throw robix::DiagnosticFailure(error("Attribute002", "Invalid attribute target", token));
            }
            if (token != "Class" && token != "Struct" && token != "Interface" &&
                token != "Abstract" && token != "Sealed" && token != "Packed" && token != "Enum" && token != "Flags" &&
                token != "Function" && token != "Async" && token != "Const" && token != "Extern" && token != "[" && token != "@")
                throw std::runtime_error("attribute requires a declaration");
        } else if (token == "Namespace" || token == "Module") packageBlock();
        else if (token == "Extension") extensionPolicy();
        else if (!activePackage.empty() && token == "Validator") registerValidator();
        else if (!activePackage.empty() && token == "Attribute") registerAttribute();
        else if (package && token == "Pattern") grammarPatternDeclaration();
        else if (!activePackage.empty() && token == "Expand") grammarExpansionDeclaration();
        else if (token == "ExitCatalog") exitCatalog();
        else if (token == "ExitMessage") customizeExitMessage(package);
        else if (token == "TerminationHandler" || token == "PanicHandler" || token == "MemoryFailureHandler") {
            const auto directive = token;
            auto& handler = token == "PanicHandler" ? panicHandler :
                            token == "MemoryFailureHandler" ? memoryFailureHandler : terminationHandler;
            if (!freestanding || package || !handler.empty())
                throw std::runtime_error(directive + " requires one application-level freestanding handler");
            advance();
            handler = identifier();
            expect(";");
        }
        else if (token == "Interface") interfaceDeclaration();
        else if (token == "Section") sectionDeclaration(package);
        else if (token == "NativeData" && nextLexeme().kind == robix::TokenKind::Identifier) nativeDataDeclaration(package);
        else if (token == "LinkerBoundary" && nextLexeme().kind == robix::TokenKind::Identifier) linkerBoundary(package);
        else if (token == "Retain" && nextLexeme().kind == robix::TokenKind::Identifier) {
            advance();
            const auto name = identifier();
            expect(";");
            if (package || !retainedSymbols.insert(placementSymbol(name)).second)
                throw robix::DiagnosticFailure(error("Layout001", "Invalid or duplicate retained symbol", name));
        }
        else if (token == "Permit") {
            if (package) throw std::runtime_error("hardware permission must be granted by the application");
            advance();
            expect("Hardware"); expect(";");
            hardwarePermission = true;
        }
        else if (token == "Enum") enumDeclaration();
        else if (token == "Flags") { advance(); enumDeclaration(true); }
        else if (token == "Record") recordDeclaration();
        else if (token == "Union") unionDeclaration();
        else if (token == "NativeUnion") nativeUnionDeclaration();
        else if (token == "Iterator") generatorDeclaration();
        else if (token == "ForeignContract") {
            if (package) throw std::runtime_error("ForeignContract belongs to an application");
            advance();
            const auto function = identifier();
            if (!external.count(function) || !foreignContracts.insert(function).second)
                throw std::runtime_error("ForeignContract requires one declaration per Extern function");
            expect("=");
            const auto policy = token;
            advance();
            std::string allocator;
            if (policy == "TakesOwnership" && token == ",") {
                advance();
                allocator = identifier();
                if (!allocators.count(allocator))
                    throw robix::DiagnosticFailure(error("Native004", "Unknown ownership-transfer allocator", allocator));
            }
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
            } else if (policy == "TakesOwnership") {
                const auto& signature = functions.at(function);
                if (!unsafeExternals.count(function) || callingConventions.count(function) || signature.result != "Void" ||
                    signature.parameters != std::vector<std::string>{"Ptr"})
                    throw robix::DiagnosticFailure(error("Native004", "Invalid ownership sink signature", "use Unsafe Extern Function(Ptr): Void with the default ABI"));
                nativeOwnershipSinks.emplace(function, allocator);
            } else if (policy == "Borrows") {
                const auto& signature = functions.at(function);
                if (signature.nativeVariadic || !unsafeExternals.count(function) ||
                    std::none_of(signature.parameters.begin(), signature.parameters.end(), rawPointerType))
                    throw robix::DiagnosticFailure(error("Native008", "Invalid borrowed foreign contract",
                        "use a fixed Unsafe Extern function with at least one pointer parameter"));
                borrowedExternals.insert(function);
            } else if (policy == "SynchronousCallback") {
                const auto& signature = functions.at(function);
                if (freestanding || signature.nativeVariadic || !unsafeExternals.count(function) ||
                    callingConventions.count(function) || signature.parameters != std::vector<std::string>{"Ptr", "Int32"} ||
                    signature.result != "Int32")
                    throw robix::DiagnosticFailure(error("Native008", "Invalid scoped callback contract",
                        "use a hosted, fixed Unsafe Extern Function(Ptr, Int32): Int32 with the default C convention"));
                scopedCallbackExternals.insert(function);
            } else if (policy != "CallerSynchronized")
                throw std::runtime_error("ForeignContract requires ThreadSafe, CallerSynchronized, Borrows, TakesOwnership, or SynchronousCallback");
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
        else if (token == "Unsafe" && !beginsUnsafeStatement()) {
            advance();
            const bool foreign = token == "Extern";
            if (foreign) advance();
            functionDeclaration(package, false, foreign, false, true);
        }
        else if (token == "Asm") {
            requireLegacySyntax(token);
            advance();
            functionDeclaration(package, false, false, false, true, false, false, false, false, {}, {}, true);
        }
        else if (token == "Async") {
            requireLegacySyntax(token);
            advance();
            functionDeclaration(package, false, false, false, false, false, false, true);
        }
        else if (token == "Await")
            diagnoseLanguageSyntax();
        else if (token == "Binary") {
            advance();
            functionDeclaration(package, false, false, false, false, false, false, false, false, {}, "Robix");
        }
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
                nativeOwnershipSinks.count(allocate) || nativeOwnershipSinks.count(release) ||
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
            const auto space = activePackage.empty() ? std::filesystem::u8path(sourcePath).stem().u8string() : activePackage;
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
            if (token == "Type") {
                advance();
                const auto target = type();
                if (privateNames.count(target) || rawPointerType(target))
                    throw robix::DiagnosticFailure(error("Package008", "Invalid type syntax target", target));
                expect(";");
                typeSyntax.emplace(name, target);
                syntaxOrigins.emplace(name, site);
                extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
                return;
            }
            if (token == "Modifier" || token == "Member") {
                const bool modifier = token == "Modifier";
                advance();
                const auto target = token;
                advance(); expect(";");
                if ((modifier && !modifierOrder().count(target)) ||
                    (!modifier && target != "Var" && target != "Const" && target != "Property" && target != "Function"))
                    throw robix::DiagnosticFailure(error("Package008", "Invalid member syntax target", target));
                auto& table = modifier ? modifierSyntax : memberSyntax;
                table.emplace(name, target);
                syntaxOrigins.emplace(name, site);
                extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
                return;
            }
            if (token == "Pattern") {
                advance();
                const auto target = token;
                advance(); expect(";");
                if (target != "Case" && target != "Default" && target != "Where" && target != "Is")
                    throw robix::DiagnosticFailure(error("Package008", "Invalid pattern syntax target", target));
                patternSyntax.emplace(name, target);
                syntaxOrigins.emplace(name, site);
                extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
                return;
            }
            if (token == "Operator" || token == "Literal") {
                const bool operation = token == "Operator";
                advance();
                if (operation) {
                    static const std::set<std::string> approved{
                        "+", "-", "*", "/", "%", "&", "|", "^", "==", "!=", "<", "<=", ">", ">="};
                    if (!approved.count(token))
                        throw robix::DiagnosticFailure(error("Package008", "Invalid operator syntax target", token));
                    operatorSyntax.emplace(name, token);
                    advance();
                } else {
                    const auto previous = std::exchange(constantContext, true);
                    const auto before = instructions.size();
                    const auto literal = value();
                    constantContext = previous;
                    if (instructions.size() != before || !constantScalar(literal.type) || !literalOperand(literal))
                        throw robix::DiagnosticFailure(error("Package008", "Literal syntax requires a scalar constant", spelling));
                    literalSyntax.emplace(name, literal);
                }
                expect(";");
                syntaxOrigins.emplace(name, site);
                extensionOwners.emplace(name, activePackage.empty() ? legacyPackage : activePackage);
                return;
            }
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
        else if (package && (token == "Infix" || contextual("Operator"))) {
            requireExtensionContract();
            contextualKeyword(token == "Infix" ? "Infix" : "Operator");
            functionDeclaration(true, true);
        }
        else if (token == "CompileTime") {
            requireLegacySyntax(token);
            advance();
            functionDeclaration(package, false, false, false, false, true, false, false, true);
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
            if (package || !script || functions.count("Main") || !classEntry.empty()) {
                auto issue = error("Unit001", "Executable statement outside an entry point",
                    package ? "package initialization must use compile-time constants; place executable code in a function" :
                    functions.count("Main") || !classEntry.empty() ? "top-level script statements conflict with Main" :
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
            definitions += std::string(freestanding ? "define i32 @main()" : "define internal i32 @Robix.Main()") +
                           " {\n" + entryStorage + instructions.lower() + "}\n";
        } else {
            diagnoseLanguageSyntax();
            throw std::runtime_error("unknown declaration '" + token + "'");
        }
    }

    void loadAssociatedSource(const std::filesystem::path& path, bool supplemental,
                              const std::vector<std::pair<std::string, std::string>>& associations = {}) {
        if (!std::filesystem::is_regular_file(path) || std::filesystem::file_size(path) > 8 * 1024 * 1024)
            throw std::runtime_error("associated source requires a regular source file of at most eight MiB");
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open associated source");
        auto savedSource = std::move(source);
        auto savedPath = std::move(sourcePath);
        auto savedToken = std::move(token);
        const auto savedPosition = position, savedStart = tokenStart;
        const bool savedScript = script;
        readingTestSubject = !supplemental;
        readingSourceFile = supplemental;
        script = false;
        sourcePath = path.generic_u8string();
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
        readingSourceFile = false;
    }

    void prepareSource() {
        size_t offset, width;
        if (const auto reason = rx_source_encoding(source.data(), source.size(), &offset, &width)) {
            robix::Diagnostic issue{robix::Severity::Error, {}, "Encoding001", reason, "Invalid source encoding"};
            issue.span = robix::SourceSpan::at(sourcePath, source, offset, offset + width);
            throw robix::DiagnosticFailure(std::move(issue));
        }
        if (sourcePath != "<interactive>") rx_filename(sourcePath.c_str());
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
             std::set<std::string> trusted, const char *path, bool records, bool traces, bool warnExit, unsigned settings,
             bool emitDebug, std::string targetAbi)
        : source(std::istreambuf_iterator<char>(input), {}), packageRoot(std::move(packages)),
          standardPackages(std::move(standard)), trustedPackages(std::move(trusted)),
          diagnosticRecords(records), runtimeDiagnostics(traces), warnRawExit(warnExit), exitSettings(settings) {
        sourcePath = path;
        abiTarget = std::move(targetAbi);
        debugInfo.enabled = emitDebug;
        prepareSource();
    }

    const std::set<std::string>& dependencies() const { return verifiedSources; }

    std::string compile(bool library, bool scriptProfile, bool freestandingProfile, uint64_t stackBudget, bool memoryReport,
                        bool strictGrowth, const std::string& inspect, const std::filesystem::path& subject,
                        const std::vector<std::pair<std::string, std::string>>& associations,
                        const std::string& allocationPolicy, bool bootstrapForeign,
                        const std::vector<std::filesystem::path>& sourceFiles,
                        std::vector<std::filesystem::path> libraryDirectories) try {
        freestanding = freestandingProfile;
        compilingLibrary = library;
        allocatorMode = allocationPolicy;
        trustedBootstrap = bootstrapForeign;
        nativeLibraryDirectories = std::move(libraryDirectories);
        inspectSession = inspect;
        script = scriptProfile;
        for (const auto& file : sourceFiles) loadAssociatedSource(file, true);
        if (!subject.empty()) loadAssociatedSource(subject, false, associations);
        if (token == "Package") {
            if (!library) throw std::runtime_error("package sources require library or verification mode");
            packageHeader({}, {});
            standalonePackage = activePackage;
            importStack.push_back(standalonePackage);
            if (activePackage == "Robix.Core") importCore();
            declarations(true);
            importStack.pop_back();
        } else declarations(false);
        if (!recoveredSyntax.empty()) {
            auto last = std::move(recoveredSyntax.back());
            recoveredSyntax.pop_back();
            throw robix::DiagnosticFailure(std::move(last));
        }
        if (!forwardFunctions.empty())
            throw robix::DiagnosticFailure(error("Call001", "Missing function definition", *forwardFunctions.begin()));
        if (hostedUnits.count("") && !functions.count("Main") && classEntry.empty())
            throw robix::DiagnosticFailure(error("Startup002", "Hosted startup requires an application entry point", "declare Main or use --Script"));
        if (!library && !functions.count("Main") && classEntry.empty() && testFunctions.empty())
            throw robix::DiagnosticFailure(error("Unit002", "Missing entry point", "missing Main function"));
        emitVirtualDispatch();
        emitNativeData();
        emitHostedEntry();
        if (!library) emitTestEntry();
        emitTerminationHandler();
        emitAttributeMetadata();
        emitLetLayouts();
        for (const auto& [spelling, key] : importScope().syntax) {
            const auto statement = statementSyntax.find(key);
            if (statement != statementSyntax.end()) {
                const auto& kind = statement->second;
                if (kind != "Var" && kind != "Mut")
                    definitions += "; robix.interactive.block " + spelling + "\n";
            }
            if (grammarExpansions.count(key))
                definitions += "; robix.interactive.expression " + spelling + "\n";
        }
        if (namespacedImports) definitions += "; robix.packages\n";
        if (!sectionPlacements.empty()) {
            std::istringstream input(definitions);
            std::string changed, line;
            while (std::getline(input, line)) {
                if (line.rfind("define ", 0) == 0) {
                    const auto begin = line.find('@') + 1;
                    const auto end = line.find('(', begin);
                    const auto match = sectionPlacements.find(line.substr(begin, end - begin));
                    if (match != sectionPlacements.end()) {
                        const auto& placement = match->second;
                        auto attributes = "section \"" + placement.name + "\" ";
                        if (placement.alignment) attributes += "align " + std::to_string(placement.alignment) + " ";
                        const auto metadata = line.find(" !", end);
                        line.insert(metadata == std::string::npos ? line.rfind('{') : metadata + 1, attributes);
                    }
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
        if (!libraryInit.empty())
            definitions += "@llvm.global_ctors = appending global [1 x { i32, ptr, ptr }] "
                           "[{ i32, ptr, ptr } { i32 65535, ptr @" + libraryInit + ", ptr null }]\n";
        if (!libraryShutdown.empty())
            definitions += "@llvm.global_dtors = appending global [1 x { i32, ptr, ptr }] "
                           "[{ i32, ptr, ptr } { i32 65535, ptr @" + libraryShutdown + ", ptr null }]\n";
        std::map<std::string, uint64_t> ownedObjectBytes;
        for (const auto& [name, object] : classes)
            if (object.ownedBytes) ownedObjectBytes.emplace(name, object.ownedBytes);
        const MemoryGrowth growth(definitions, std::move(ownedObjectBytes));
        if (const auto violation = growth.suspensionInLock(); !violation.empty())
            throw robix::DiagnosticFailure(error("Lock003", "Lock body can reach a suspension or unverifiable call", violation));
        if (!asyncFunctions.empty()) {
            std::set<std::string> unsynchronized;
            for (const auto& name : external)
                if (!threadSafeExternals.count(name)) unsynchronized.insert(symbol(name));
            for (const auto& [name, site] : asyncSites) {
                const auto violation = growth.unsynchronizedCallFrom(symbol(name), unsynchronized);
                if (violation.empty()) continue;
                auto issue = error("Async009", "Asynchronous function reaches unverifiable concurrent access", violation);
                issue.span = site;
                throw robix::DiagnosticFailure(std::move(issue));
            }
        }
        const auto budget = growth.verify(stackBudget, strictGrowth, localMemoryBudgets, noAllocationContracts, growthRisks,
                                          trustedGrowthBounds);
        if (memoryReport) {
            growth.report(std::cerr, budget, growthRisks, trustedGrowthBounds);
            if (!library && !freestanding && (startupCalls || startupBytes))
                std::cerr << "Hosted startup global bytes=" << startupBytes << ", initializer calls=" << startupCalls << '\n';
        }
        for (const auto& [function, effect] : assemblyOwnership)
            definitions += "; robix.assembly.contract " + symbol(function) + "\n";
        for (const auto& name : nativeLibraryOrder) definitions += "; robix.native.library " + name + "\n";
        if (nativeHardwareUsed) definitions += "\n; robix.native.hardware\n";
        if (freestanding) definitions += "\n; robix.freestanding\n";
        if (budget) {
            declareCleanupRuntime();
            if (llvmIntrinsics.insert("@llvm.trap").second)
                definitions += "declare void @llvm.trap()\n";
        }
        const std::string target = abiTarget == "WindowsARM64" ? "target triple = \"aarch64-pc-windows-msvc\"\n" :
                                   abiTarget == "LinuxARM64" ? "target triple = \"aarch64-unknown-linux-gnu\"\n" :
                                   abiTarget == "BareMetalX64" ? "target triple = \"x86_64-unknown-none-elf\"\n" :
                                   abiTarget == "BareMetalARM64" ? "target triple = \"aarch64-none-elf\"\n" : "";
        return target + growth.enforce(definitions, budget, freestanding) + debugInfo.metadata(sourcePath, freestanding);
    } catch (const robix::DiagnosticFailure&) {
        for (const auto& issue : recoveredSyntax) report(issue);
        throw;
    } catch (const MemoryGrowth::Failure& failure) {
        auto issue = error(failure.code, "Memory growth verification failed", failure.what());
        if (issue.code == "Growth006") issue.suggestion = "Review the declared capacity and the configured byte limit.";
        if (issue.code == "Growth007") issue.suggestion = "Provide a verified bound for the call or storage in question.";
        throw robix::DiagnosticFailure(std::move(issue));
    } catch (const std::runtime_error& failure) {
        for (const auto& issue : recoveredSyntax) report(issue);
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
        issue.span = robix::SourceSpan::at(path.u8string(), source, offset, offset + width);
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

static void printSyntaxRegistry() {
    using Status = robix::SyntaxStatus;
    for (const auto& entry : robix::languageSyntax) {
        const auto status = entry.status == Status::Extension ? "Extension" : entry.status == Status::Legacy ? "Legacy" :
                            entry.status == Status::GrammarPart ? "GrammarPart" : "Staged";
        const auto domain = std::string(robix::languagePackage) + "." + std::string(entry.domain);
        std::cout << "{\"Word\":" << robix::jsonString(std::string(entry.spelling))
                  << ",\"Namespace\":" << robix::jsonString(domain)
                  << ",\"Status\":" << robix::jsonString(status)
                  << ",\"Version\":" << robix::jsonString(std::string(robix::languageSyntaxVersion))
                  << ",\"Edition\":1}\n";
    }
}

int robix::seedMain(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--Keywords") { printKeywords(); return 0; }
    if (argc == 2 && std::string(argv[1]) == "--SyntaxRegistry") { printSyntaxRegistry(); return 0; }
    if (argc == 2 && std::string(argv[1]) == "--DiagnosticRegistry") {
        for (const auto& rule : robix::diagnosticRules)
            std::cout << "{\"Family\":" << robix::jsonString(std::string(rule.family))
                      << ",\"Section\":" << robix::jsonString(std::string(rule.section))
                      << ",\"Document\":" << robix::jsonString("Documentation/Specification/" + std::string(rule.document))
                      << ",\"CodeStatus\":" << robix::jsonString(std::string(robix::diagnosticRegistryStatus))
                      << ",\"ReconciliationPhase\":" << robix::diagnosticRegistryReconciliationPhase << "}\n";
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--Tokens") {
        try { return inspectTokens(std::filesystem::u8path(argv[2])); }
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
    std::string abiTarget;
    if (first + 1 < argc && std::string(argv[first]) == "--AbiTarget") {
        abiTarget = argv[first + 1];
        if (!freestanding || (abiTarget != "WindowsARM64" && abiTarget != "LinuxARM64" &&
                              abiTarget != "BareMetalX64" && abiTarget != "BareMetalARM64")) {
            std::cerr << "AbiTarget requires a supported target and Freestanding IR output\n";
            return 1;
        }
        first += 2;
    }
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
    const bool interactiveSource = first < argc && std::string(argv[first]) == "--InteractiveSource";
    if (interactiveSource) ++first;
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
    const bool emitDebug = first < argc && std::string(argv[first]) == "--DebugInfo";
    if (emitDebug) ++first;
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
    std::vector<std::filesystem::path> sourceFiles, libraryDirectories;
    while (first + 1 < argc && std::string(argv[first]) == "--LibraryDirectory") {
        const auto directory = std::filesystem::absolute(std::filesystem::u8path(argv[first + 1]));
        if (!std::filesystem::is_directory(directory)) {
            std::cerr << "Native006: missing LibraryDirectory " << directory.u8string() << '\n';
            return 1;
        }
        libraryDirectories.push_back(directory);
        first += 2;
    }
    while (first + 1 < argc && std::string(argv[first]) == "--SourceFile") {
        const auto file = std::filesystem::weakly_canonical(std::filesystem::u8path(argv[first + 1]));
        if (file.extension() != ".rx" || file.filename().u8string().find(".test.rx") != std::string::npos ||
            sourceFiles.size() == 128 || std::find(sourceFiles.begin(), sourceFiles.end(), file) != sourceFiles.end())
            return 1;
        sourceFiles.push_back(file);
        first += 2;
    }
    std::vector<std::pair<std::string, std::string>> associations;
    if (first + 1 < argc && std::string(argv[first]) == "--TestSubject") {
        subject = std::filesystem::weakly_canonical(std::filesystem::u8path(argv[first + 1]));
        first += 2;
        while (first + 2 < argc && std::string(argv[first]) == "--TestDeclaration") {
            const std::string kind = argv[first + 1];
            if (kind != "Function" && kind != "Class" && kind != "Method") return 1;
            associations.emplace_back(kind, argv[first + 2]);
            first += 3;
        }
    }
    if (first + 1 < argc && std::string(argv[first]) == "--DependencyReport") {
        dependencyReport = std::filesystem::u8path(argv[first + 1]);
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
        const auto path = std::filesystem::weakly_canonical(std::filesystem::u8path(argv[first]));
        if (std::find(sourceFiles.begin(), sourceFiles.end(), path) != sourceFiles.end())
            throw std::runtime_error("supplemental source duplicates the entry file");
        if (path.extension()==".rxu" || path.extension()==".rx3d")
            throw robix::DiagnosticFailure({robix::Severity::Error, argv[first], "Unit004",
                                            "reserved for future development", "Reserved source format"});
        if (path.extension()!=".rx")
            throw robix::DiagnosticFailure({robix::Severity::Error, argv[first], "Unit005",
                                            "source requires .rx or .test.rx", "Unsupported source format"});
        const auto testFile = [](const std::filesystem::path& file) {
            const auto name = file.filename().u8string();
            return name.size() > 8 && name.compare(name.size() - 8, 8, ".test.rx") == 0;
        };
        if (!subject.empty() && (!testFile(path) || subject.extension() != ".rx" || testFile(subject)))
            throw std::runtime_error("TestSubject requires a .test.rx suite and an ordinary .rx subject");
        const std::filesystem::path destination = std::filesystem::u8path(argv[first + 1]);
        if (destination.extension()!=".ll") throw std::runtime_error("IR output requires .ll");
        if (std::filesystem::is_symlink(destination) ||
            (std::filesystem::exists(destination) && std::filesystem::hard_link_count(destination)>1))
            throw std::runtime_error("refusing to overwrite linked IR output");
        for (auto dir=path.parent_path(); !dir.empty(); dir=dir.parent_path()) {
            bool found=false;
            for (const auto& entry : std::filesystem::directory_iterator(dir)) {
                if (entry.path().extension()==".rxp" && entry.is_regular_file()) {
                    rx_project(path.generic_u8string().c_str(), entry.path().generic_u8string().c_str());
                    found=true;
                }
            }
            if (found || dir==dir.root_path()) break;
        }
        if (std::filesystem::exists(path) && (!std::filesystem::is_regular_file(path) ||
                                             std::filesystem::file_size(path) > 8 * 1024 * 1024))
            throw std::runtime_error("input requires a regular source file of at most eight MiB");
        std::ifstream input(path, std::ios::binary);
        if (!input) throw std::runtime_error("cannot open source: " + path.u8string());
        const auto packages = packageRoot.empty() ? (subject.empty() ? path : subject).parent_path() / "Packages" :
                                                    std::filesystem::u8path(packageRoot);
        const auto toolDirectory = std::filesystem::absolute(std::filesystem::u8path(argv[0])).parent_path();
        const auto installation = robix::installationRoot(toolDirectory);
        const auto standard = installation.empty() ? toolDirectory / "Packages" : installation / "Packages/Builtin";
        Compiler compiler(input, packages, standard, std::move(trusted), interactiveSource ? "<interactive>" : argv[first],
                          diagnosticRecords, runtimeDiagnostics, warnRawExit, exitSettings, emitDebug, std::move(abiTarget));
        const auto ir = compiler.compile(library, script, freestanding, stackBudget, memoryReport, strictGrowth,
                                         inspect, subject, associations, allocatorMode, bootstrapForeign, sourceFiles,
                                         std::move(libraryDirectories));
        std::ofstream output(destination);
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
    return 0;
}
