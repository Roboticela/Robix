#ifndef ROBIX_MEMORY_GROWTH_H
#define ROBIX_MEMORY_GROWTH_H

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

class MemoryGrowth {
public:
    struct Failure : std::runtime_error {
        const char* code;
        Failure(const char* diagnostic, const std::string& reason) : std::runtime_error(reason), code(diagnostic) {}
    };

private:
    struct Function {
        uint64_t frame = 256; // Accounting allowance for implicit per-call state.
        size_t heapSites = 0;
        size_t loopSites = 0;
        size_t boundedUpdates = 0;
        size_t atomicSites = 0;
        std::vector<uint64_t> capacityBounds;
        bool indirect = false;
        bool unsynchronizedNativeAccess = false;
        bool suspends = false;
        bool indirectUnderLock = false;
        std::set<std::string> callsUnderLock;
        std::set<std::string> loopCalls;
        std::set<std::string> calls;
    };
    std::map<std::string, Function> functions;
    std::map<std::string, std::string> layouts;
    std::map<std::string, uint64_t> ownedObjectBytes;
    std::set<std::string> recursiveFrames;
    bool indirect = false;

    static uint64_t add(uint64_t left, uint64_t right) {
        if (left > UINT64_MAX - right) throw Failure("Growth003", "stack estimate overflow");
        return left + right;
    }

    uint64_t sizeOf(const std::string& type) const {
        if (type == "ptr" || type.rfind("ptr addrspace(", 0) == 0) return sizeof(void*);
        if (type == "float") return 4;
        if (type == "double") return 8;
        if (!type.empty() && type[0] == 'i') return add(std::stoull(type.substr(1)), 7) / 8;
        if (!type.empty() && type[0] == '[') {
            const auto delimiter = type.find(" x ");
            const auto count = std::stoull(type.substr(1, delimiter - 1));
            const auto item = sizeOf(type.substr(delimiter + 3, type.size() - delimiter - 4));
            if (item && count > UINT64_MAX / item) throw Failure("Growth003", "stack estimate overflow");
            return count * item;
        }
        const auto found = layouts.find(type);
        const auto brace = type.find('{');
        const auto end = type.rfind('}');
        std::string fields;
        if (found != layouts.end()) fields = found->second;
        else if (brace != std::string::npos && end != std::string::npos)
            fields = type.substr(brace + 1, end - brace - 1);
        else throw Failure("Growth007", "cannot estimate stack layout " + type);
        uint64_t bytes = 0;
        size_t start = 0;
        unsigned depth = 0;
        for (size_t index = 0; index <= fields.size(); ++index) {
            const auto ch = index == fields.size() ? ',' : fields[index];
            if (ch == '[' || ch == '{' || ch == '<' || ch == '(') ++depth;
            if (ch == ']' || ch == '}' || ch == '>' || ch == ')') --depth;
            if (ch != ',' || depth) continue;
            const auto field = fields.substr(start, index - start);
            start = index + 1;
            const auto first = field.find_first_not_of(' ');
            if (first == std::string::npos) continue;
            const auto storage = field.substr(first, field.find_last_not_of(' ') - first + 1);
            bytes = add(bytes, add(sizeOf(storage), 15));
        }
        return bytes;
    }

    static std::string functionName(const std::string& line) {
        const auto start = line.find('@');
        const auto end = line.find('(', start);
        return line.substr(start + 1, end - start - 1);
    }

    static std::string callOperand(const std::string& line, size_t signature) {
        if (line.find(" asm ", signature) != std::string::npos) return {};
        for (auto opening = line.find('(', signature); opening != std::string::npos;
             opening = line.find('(', opening + 1)) {
            const auto space = line.rfind(' ', opening);
            if (space == std::string::npos || space + 1 >= opening) continue;
            if (line[space + 1] == '@' || line[space + 1] == '%')
                return line.substr(space + 1, opening - space - 1);
        }
        return {};
    }

    static bool analyzed(const std::string& name) {
        return name.rfind("robix.cleanup.", 0) != 0 && name.rfind("robix.growth.", 0) != 0 &&
               name != "rx_RobixFatal" && name != "rx_RobixExitStart" && name != "rx_RobixExit" &&
               name != "robix.terminate";
    }

public:
    MemoryGrowth(const std::string& ir, std::map<std::string, uint64_t> objectBytes) : ownedObjectBytes(std::move(objectBytes)) {
        std::istringstream input(ir);
        std::string line;
        while (std::getline(input, line)) {
            const auto structure = line.find(" = type ");
            if (line.empty() || line.front() != '%' || structure == std::string::npos) continue;
            const auto brace = line.find('{', structure);
            if (brace == std::string::npos) continue;
            layouts.emplace(line.substr(0, structure), line.substr(brace + 1, line.rfind('}') - brace - 1));
        }
        input.clear();
        input.seekg(0);
        std::string current;
        Function* function = nullptr;
        unsigned loopDepth = 0, lockDepth = 0;
        std::vector<std::pair<uint64_t, uint64_t>> scopeBudgets;
        while (std::getline(input, line)) {
            if (line.rfind("define ", 0) == 0) {
                loopDepth = 0;
                lockDepth = 0;
                current = functionName(line);
                function = analyzed(current) && line.rfind("define x86_intrcc ", 0) != 0 ? &functions[current] : nullptr;
            } else if (line == "}") {
                function = nullptr;
            } else if (function) {
                const std::string scopePrefix = "  ; robix.scope.budget ";
                if (line.rfind(scopePrefix, 0) == 0)
                    scopeBudgets.emplace_back(std::stoull(line.substr(scopePrefix.size())), 0);
                if (line == "  ; robix.scope.end") {
                    if (scopeBudgets.back().second > scopeBudgets.back().first)
                        throw Failure("Growth006", "scope stack budget exceeded in " + current);
                    scopeBudgets.pop_back();
                }
                if (line == "  ; robix.loop.begin") ++loopDepth;
                if (line == "  ; robix.loop.end" && loopDepth) --loopDepth;
                if (line == "  ; robix.native.unsynchronized") function->unsynchronizedNativeAccess = true;
                if (line == "  ; robix.native.atomic") ++function->atomicSites;
                if (line == "  ; robix.await") function->suspends = true;
                if (line == "  ; robix.lock.begin") ++lockDepth;
                if (line == "  ; robix.lock.end" && lockDepth) --lockDepth;
                if (line == "  ; robix.heap.allocate") {
                    ++function->heapSites;
                    if (loopDepth) ++function->loopSites;
                }
                const std::string capacityPrefix = "  ; robix.heap.capacity ";
                if (line.rfind(capacityPrefix, 0) == 0)
                    function->capacityBounds.push_back(std::stoull(line.substr(capacityPrefix.size())));
                for (const std::string cleanup : {"  ; robix.let.cleanup ", "  ; robix.deferred.cleanup "}) {
                    if (line.rfind(cleanup, 0) != 0) continue;
                    const auto target = line.substr(cleanup.size());
                    function->calls.insert(target);
                    if (loopDepth) function->loopCalls.insert(target);
                    if (lockDepth) function->callsUnderLock.insert(target);
                    break;
                }
                const auto storage = line.find(" = alloca ");
                const auto call = line.find("call ");
                if (storage != std::string::npos) {
                    const auto alignment = line.find(", align ", storage);
                    const auto layout = line.substr(storage + 10, alignment == std::string::npos ?
                        std::string::npos : alignment - storage - 10);
                    const auto overhead = alignment == std::string::npos ? UINT64_C(15) :
                        std::max<uint64_t>(15, std::stoull(line.substr(alignment + 8)) - 1);
                    const auto charge = add(sizeOf(layout), overhead);
                    function->frame = add(function->frame, charge);
                    for (auto& scope : scopeBudgets) scope.second = add(scope.second, charge);
                } else if (call != std::string::npos) {
                    const auto target = callOperand(line, call + 5);
                    if (loopDepth && target == "@rx_mem_group_add") ++function->boundedUpdates;
                    if (!target.empty() && target.front() == '@' && target != "@rx_RobixFatal" && target != "@rx_RobixExitStart" &&
                        target != "@rx_RobixExit" && target != "@robix.terminate") {
                        function->calls.insert(target.substr(1));
                        if (loopDepth) function->loopCalls.insert(target.substr(1));
                        if (lockDepth) function->callsUnderLock.insert(target.substr(1));
                    } else if (target.empty() || target.front() != '@') {
                        function->indirect = true;
                        if (lockDepth) function->indirectUnderLock = true;
                    }
                }
            }
        }
        std::map<std::string, int> visit;
        std::vector<std::string> path;
        std::function<void(const std::string&)> follow = [&](const std::string& name) {
            if (visit[name] == 1) {
                recursiveFrames.insert(std::find(path.begin(), path.end(), name), path.end());
                return;
            }
            if (visit[name] == 2) return;
            visit[name] = 1;
            path.push_back(name);
            for (const auto& target : functions.at(name).calls)
                if (functions.count(target)) follow(target);
            path.pop_back();
            visit[name] = 2;
        };
        for (const auto& [name, function] : functions) {
            follow(name);
            if (function.indirect) indirect = true;
        }
    }

    static bool knownRuntime(const std::string& target) {
        return target.rfind("llvm.", 0) == 0 || target.rfind("robix.cleanup.", 0) == 0 ||
               target.rfind("rx_mem_", 0) == 0 || target == "malloc" || target == "free" ||
               target == "rx_RobixHostedStart" || target == "rx_RobixEnvironmentValue" ||
               target == "rx_RobixReadStandardCharacter" || target == "rx_RobixWriteStandardText" ||
               target == "rx_RobixUnhandledExit";
    }

    std::string unsynchronizedCallFrom(const std::string& root, const std::set<std::string>& nativeCalls) const {
        std::set<std::string> seen;
        std::vector<std::string> remaining{root};
        while (!remaining.empty()) {
            const auto name = remaining.back();
            remaining.pop_back();
            if (!seen.insert(name).second) continue;
            if (nativeCalls.count(name)) return name;
            const auto found = functions.find(name);
            if (found == functions.end()) continue;
            if (found->second.unsynchronizedNativeAccess || found->second.indirect) return name;
            remaining.insert(remaining.end(), found->second.calls.begin(), found->second.calls.end());
        }
        return {};
    }

    uint64_t storageSize(const std::string& layout) const { return sizeOf(layout); }

    bool mayReach(const std::vector<std::string>& roots, const std::string& target) const {
        auto pending = roots;
        std::set<std::string> visited;
        while (!pending.empty()) {
            auto name = std::move(pending.back());
            pending.pop_back();
            if (name == target) return true;
            if (!visited.insert(name).second) continue;
            const auto found = functions.find(name);
            if (found == functions.end()) continue;
            if (found->second.indirect) return true;
            pending.insert(pending.end(), found->second.calls.begin(), found->second.calls.end());
        }
        return false;
    }

    std::string suspensionInLock() const {
        auto reachable = std::set<std::string>{};
        std::map<std::string, std::vector<std::string>> callers;
        std::vector<std::string> pending;
        for (const auto& [name, function] : functions) {
            if (function.indirectUnderLock) return name;
            if (function.suspends || function.indirect) pending.push_back(name);
            for (const auto& target : function.calls) callers[target].push_back(name);
        }
        while (!pending.empty()) {
            const auto name = pending.back();
            pending.pop_back();
            if (!reachable.insert(name).second) continue;
            const auto found = callers.find(name);
            if (found != callers.end())
                pending.insert(pending.end(), found->second.begin(), found->second.end());
        }
        for (const auto& [name, function] : functions)
            for (const auto& target : function.callsUnderLock)
                if (reachable.count(target)) return name + " calls " + target;
        return {};
    }

    void verifyEffect(const std::string& root) const {
        std::set<std::string> seen;
        std::vector<std::string> remaining{root};
        while (!remaining.empty()) {
            auto name = remaining.back();
            remaining.pop_back();
            if (!seen.insert(name).second) continue;
            const auto found = functions.find(name);
            if (found == functions.end())
                throw Failure("Growth007", "memory effect for " + root + " cannot verify call to " + name);
            const auto& effect = found->second;
            if (effect.heapSites || effect.indirect)
                throw Failure("Growth008", "NoAllocation contract violated by " + name);
            for (const auto& target : effect.calls) {
                if (target.rfind("llvm.", 0) == 0 || target.rfind("robix.cleanup.", 0) == 0)
                    continue;
                remaining.push_back(target);
            }
        }
    }

    uint64_t verify(uint64_t budget, bool strict,
                    const std::map<std::string, uint64_t>& localBudgets,
                    const std::set<std::string>& noAllocation,
                    const std::map<std::string, std::string>& risks,
                    const std::map<std::string, uint64_t>& trustedBounds) const {
        for (const auto& name : noAllocation) verifyEffect(name);
        for (const auto& [name, limit] : localBudgets) {
            bool matched = false;
            for (const auto& [function, data] : functions) {
                if (function != name && function.rfind(name + ".", 0) != 0) continue;
                matched = true;
                if (data.frame > limit)
                    throw Failure("Growth006", "local stack budget exceeded by " + function + " (" +
                        std::to_string(data.frame) + " estimated bytes, limit " + std::to_string(limit) + ")");
            }
            if (layouts.count("%class." + name)) {
                matched = true;
                const auto owned = ownedObjectBytes.count(name) ? ownedObjectBytes.at(name) : 0;
                if (add(sizeOf("%class." + name), owned) > limit)
                    throw Failure("Growth006", "object storage budget exceeded by " + name);
            }
            if (!matched) throw Failure("Growth006", "unknown memory budget target " + name);
        }
        if (strict && !budget && !recursiveFrames.empty())
            throw Failure("Growth007", "recursive growth requires an explicit StackBudget in strict growth mode");
        for (const auto& [name, function] : functions) {
            if (budget && function.frame > budget)
                throw Failure("Growth006", "stack budget exceeded by " + name + " (" +
                              std::to_string(function.frame) + " estimated bytes, limit " + std::to_string(budget) + ")");
            if (!strict) continue;
            if (function.indirect)
                throw Failure("Growth007", "unresolved indirect memory growth in " + name);
            for (const auto& target : function.calls) {
                if (trustedBounds.count(target)) continue;
                const auto risk = risks.find(target);
                if (risk != risks.end())
                    throw Failure("Growth007", "unresolved " + risk->second + " growth in " + name +
                                             " through " + target);
                if (!functions.count(target) && !knownRuntime(target))
                    throw Failure("Growth007", "unresolved external memory growth in " + name +
                                             " through " + target);
            }
        }
        return budget;
    }

    void report(std::ostream& output, uint64_t budget,
                const std::map<std::string, std::string>& risks,
                const std::map<std::string, uint64_t>& trustedBounds) const {
        output << "Memory growth: tracked stack budget=" << budget
               << ", recursive calls=" << (!recursiveFrames.empty() ? "yes" : "no")
               << ", indirect calls=" << (indirect ? "yes" : "no") << '\n';
        for (const auto& [name, function] : functions) {
            std::set<std::string> seen;
            std::vector<std::string> remaining{name};
            size_t reachable = 0;
            bool unresolved = false;
            while (!remaining.empty()) {
                const auto current = remaining.back();
                remaining.pop_back();
                if (!seen.insert(current).second) continue;
                const auto& item = functions.at(current);
                reachable += item.heapSites;
                unresolved |= item.indirect || recursiveFrames.count(current) != 0;
                for (const auto& target : item.calls) {
                    if (functions.count(target)) remaining.push_back(target);
                    else if (!trustedBounds.count(target) && target.rfind("rx_", 0) == 0 && target.rfind("rx_mem_", 0) != 0)
                        unresolved = true;
                }
            }
            for (const auto& target : function.calls) {
                const auto trusted = trustedBounds.find(target);
                if (trusted != trustedBounds.end()) {
                    output << "  " << name << ": trusted external growth through " << target
                           << " <= " << trusted->second << " bytes\n";
                    continue;
                }
                const auto risk = risks.find(target);
                if (risk != risks.end())
                    output << "  " << name << ": potential " << risk->second << " growth through " << target
                           << (function.loopCalls.count(target) ? " in a loop" : "") << '\n';
            }
            output << "  " << name << ": estimated frame=" << function.frame
                   << ", direct heap allocation sites=" << function.heapSites
                   << ", sites in loop bodies=" << function.loopSites
                   << ", bounded group updates in loops=" << function.boundedUpdates
                   << ", statically reachable heap sites=" << reachable
                   << ", unresolved call effects=" << (unresolved ? "yes" : "no") << '\n';
            for (const auto capacity : function.capacityBounds)
                output << "    collection capacity <= " << capacity << " elements\n";
            if (function.atomicSites)
                output << "    native atomic operations=" << function.atomicSites << '\n';
        }
        output << "  Frame estimates describe explicit storage and a call allowance. "
                  "Heap site counts are potential allocation churn, not leaked bytes. "
                  "Group retention is limited by capacity. "
                  "Allocator reservations and process memory are outside the estimate.\n";
    }

    std::string enforce(const std::string& ir, uint64_t budget, bool freestanding) const {
        if (!budget) return ir;
        std::string result = "@robix.growth.used = internal ";
        if (!freestanding) result += "thread_local ";
        result += "global i64 0\n";
        std::istringstream input(ir);
        std::string line;
        bool guarded = false;
        while (std::getline(input, line)) {
            if (line.rfind("define ", 0) == 0) {
                const auto found = functions.find(functionName(line));
                guarded = found != functions.end();
                result += line + '\n';
                if (!guarded) continue;
                const auto charge = std::to_string(found->second.frame);
                result += "  %growth.previous = load i64, ptr @robix.growth.used\n"
                          "  %growth.failed = icmp ugt i64 %growth.previous, " +
                          std::to_string(budget - found->second.frame) +
                          "\n  br i1 %growth.failed, label %growth.fail, label %growth.body\n"
                          "growth.fail:\n  call void @robix.cleanup.unwind()\n"
                          "  call void @llvm.trap()\n  unreachable\n"
                          "growth.body:\n  %growth.next = add i64 %growth.previous, " + charge +
                          "\n  store i64 %growth.next, ptr @robix.growth.used\n";
                continue;
            }
            if (guarded && line.rfind("  ret ", 0) == 0)
                result += "  store i64 %growth.previous, ptr @robix.growth.used\n";
            result += line + '\n';
        }
        return result;
    }
};

#endif
