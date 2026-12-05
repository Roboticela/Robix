#include "InterpreterDriver.h"
#include "InterpreterExecutionState.h"
#include "ExitCode.h"
#include "ExitReport.h"
#include "NativeRuntime.h"
#include "RuntimePlatform.h"
#include "ToolchainLayout.h"
#include <cctype>
#include <charconv>
#include <chrono>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <sstream>
#include <stdexcept>

using namespace robix::driver;

namespace robix::driver {
static void replace(std::string& text, const std::string& from, const std::string& to) {
    size_t index = 0;
    while ((index = text.find(from, index)) != std::string::npos) {
        text.replace(index, from.size(), to);
        index += to.size();
    }
}

// LLVM symbols may also appear as bytes inside string literals. Match the
// tokens outside quoted text and preserve the original program data.
static std::string interpreterSymbols(const std::string& code, bool lowerExtrema = false, bool hosted = false) {
    static const std::map<std::string, std::string> hostedSymbols = {
        {"@rx_RobixHostedStart", "@rx_interpreter_hosted_start"},
        {"@rx_RobixEnvironmentValue", "@rx_interpreter_environment_value"},
        {"@rx_RobixReadStandardCharacter", "@rx_interpreter_read_standard_character"},
        {"@rx_RobixWriteStandardText", "@rx_interpreter_write_standard_text"},
        {"@rx_RobixUnhandledExit", "@rx_interpreter_unhandled_exit"},
    };
    std::string result;
    bool quoted = false;
    for (size_t i = 0; i < code.size();) {
        if (code[i] == '"') quoted = !quoted;
        if (quoted && code[i] == '\\' && i + 1 < code.size()) {
            result.append(code, i, 2);
            i += 2;
            continue;
        }
        if (!quoted && code[i] == '@') {
            size_t end = i + 1;
            while (end < code.size() && (std::isalnum(static_cast<unsigned char>(code[end])) ||
                   code[end] == '_' || code[end] == '.' || code[end] == '$' || code[end] == '-')) ++end;
            const auto symbol = code.substr(i, end - i);
            if (hosted) {
                const auto found = hostedSymbols.find(symbol);
                result += found == hostedSymbols.end() ? symbol : found->second;
            } else if (lowerExtrema) {
                const auto operation = symbol.size() >= 11 ? symbol.substr(6, 5) : "";
                if (symbol.rfind("@llvm.", 0) == 0 &&
                    (operation == "smin." || operation == "smax." || operation == "umin." || operation == "umax."))
                    result += "@robix.interpreter." + symbol.substr(6);
                else result += symbol;
            } else if (symbol == "@llvm.trap") result += "@rx_interpreter_trap";
#ifdef _WIN32
            else if (symbol == "@malloc") result += "@rx_interpreter_malloc";
            else if (symbol == "@free") result += "@rx_interpreter_free";
#endif
            else result += symbol;
            i = end;
            continue;
        }
        result += code[i++];
    }
    return result;
}

static bool reportRuntime(const robix::Terminal& terminal, std::string& output, const std::string& token) {
    const auto start = output.find("\nRobixFatal:" + token + "\t");
    if (start == std::string::npos) return false;
    const auto trailer = output.find("\nRobixTraceEnd:" + token, start);
    if (trailer == std::string::npos) return false;
    const auto end = output.find('\n', trailer + 1);
    if (end == std::string::npos) return false;
    std::istringstream trace(output.substr(start + 1, trailer - start));
    auto fields = [](const std::string& record) {
        std::istringstream input(!record.empty() && record.back() == '\r' ? record.substr(0, record.size() - 1) : record);
        std::vector<std::string> parts;
        for (std::string part; std::getline(input, part, '\t');) parts.push_back(std::move(part));
        return parts;
    };
    auto location = [](const std::vector<std::string>& parts, size_t file) {
        robix::SourceSpan span{parts[file]};
        const auto& line = parts[file + 1];
        const auto& column = parts[file + 2];
        std::from_chars(line.data(), line.data() + line.size(), span.line);
        std::from_chars(column.data(), column.data() + column.size(), span.column);
        span.endLine = span.line;
        span.endColumn = span.column;
        return span;
    };
    std::string line;
    std::getline(trace, line);
    const auto header = fields(line);
    if (header.size() != 6 || (header[1] != "Runtime001" && header[1] != "Panic001" && header[1] != "Exception004")) return false;
    robix::Diagnostic issue{robix::Severity::Fatal, {}, header[1], header[5],
                            header[1] == "Exception004" ? "Unhandled exception" : "Runtime safety failure"};
    issue.span = location(header, 2);
    while (std::getline(trace, line) && issue.related.size() < 32) {
        const auto frame = fields(line);
        if (frame.size() != 5 || frame.front() != "RobixFrame") break;
        issue.related.push_back({"In " + frame[4], location(frame, 1)});
    }
    terminal.diagnostic(issue);
    const auto boundary = start && output[start - 1] == '\r' && output[end - 1] == '\r' ? start - 1 : start;
    output.erase(boundary, end + 1 - boundary);
    return true;
}

int interpret(const fs::path& base, const fs::path& work, const fs::path& ir, bool debug,
                     const robix::Terminal& terminal, const fs::path& output,
                     int exitReport, bool exitTime, const Arguments& programArguments) {
    auto input = read(ir);
    if (input.find("\n; robix.freestanding\n") != std::string::npos ||
        input.find("\n; robix.freestanding\r\n") != std::string::npos)
        throw std::runtime_error("freestanding modules require native execution");
    if (input.rfind("; robix.native.hardware", 0) == 0 ||
        input.find("\n; robix.native.hardware") != std::string::npos)
        throw std::runtime_error("hardware operations require native execution");
    const InterpreterExecutionState execution(input, terminal, exitReport, exitTime);
    std::string reportToken;
    if (execution.capture) {
        std::random_device random;
        reportToken = std::to_string(random()) + "-" + std::to_string(random()) + "-" + std::to_string(random());
    }
    const std::string streamMarker = "\n; robix.hosted.streams ";
    if (const auto marker = input.find(streamMarker); marker != std::string::npos) {
        unsigned streams = 0;
        std::from_chars(input.data() + marker + streamMarker.size(), input.data() + input.size(), streams);
        const char* missing = (streams & RobixHostedInput) && !rx_platform_stream_available(stdin) ? "standard input" :
            (streams & RobixHostedOutput) && output.empty() && !execution.capture &&
             !rx_platform_stream_available(stdout) ? "standard output" : nullptr;
        if (missing) {
            terminal.diagnostic({robix::Severity::Fatal, "Robix", "Startup001",
                                 std::string("cannot initialize ") + missing, "Hosted startup failure"});
            return 1;
        }
    }
    fs::path inputPath = ir;
    auto hosted = interpreterSymbols(input, false, true);
    const bool hostedServices = hosted != input;
    if (execution.structuredRuntime || execution.typedExit || hostedServices) {
        if (hostedServices) input = std::move(hosted);
        if (input.find("; robix.hosted.environment") != std::string::npos) {
            replace(input, "\ndefine i32 @main(i32 %argc, ptr %argv) {",
                "\ndeclare void @rx_interpreter_set_environment(ptr)\n"
                "define i32 @main(i32 %argc, ptr %argv, ptr %envp) {\n"
                "  call void @rx_interpreter_set_environment(ptr %envp)");
        }
        if (execution.structuredRuntime)
            replace(input, "@rx_RobixFatal(", "@rx_interpreter_record(");
        if (execution.typedExit) {
            replace(input, "@rx_RobixExit(", execution.reportExit ? "@rx_interpreter_exit_record(" :
                                                                "@rx_interpreter_exit_silent(");
            replace(input, "@rx_RobixExitStart(", "@rx_interpreter_exit_start(");
        }
        if (execution.capture)
            input += "\n@robix.report.token = private constant [" + std::to_string(reportToken.size() + 1) +
                     " x i8] c\"" + reportToken + "\\00\"\n"
                     "@rx_interpreter_report_token = constant ptr @robix.report.token\n";
        inputPath = work / "Instrumented.ll";
        write(inputPath, input);
    }
    const auto linked = (work / "Program.bc").u8string();
    const auto textual = work / "Interpreted.ll";
    auto runTool = [&](const Arguments& args, const fs::path& destination = fs::path{}) {
        const auto errors = work / "InterpreterDiagnostics.txt";
        const auto result = execute(args, errors, destination);
        auto messages = read(errors);
        if (messages.find("Stack dump:") != std::string::npos) {
            terminal.diagnostic({robix::Severity::Fatal, "Robix", "Internal002",
                                 "the LLVM engine terminated unexpectedly", "Interpreter defect"});
            return result;
        }
        std::istringstream lines(messages);
        for (std::string line; std::getline(lines, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            terminal.diagnostic(line, result != 0);
        }
        return result;
    };
    const auto prepared = work / "ConfiguredProgram.ll";
    const auto host = work / "ConfiguredHost.ll";
    const auto memory = work / "ConfiguredMemory.ll";
    auto status = prepareLLVM(base, inputPath, prepared, &terminal, "Robix");
    if (status) return status;
    status = prepareLLVM(base, robix::supportFile(base, "Host.ll"), host, &terminal, "Robix");
    if (status) return status;
    status = prepareLLVM(base, robix::supportFile(base, "InterpreterMemory.ll"), memory, &terminal, "Robix");
    if (status) return status;
    status = runTool({"llvm-link", "--only-needed", prepared.u8string(), host.u8string(), "-o", linked});
    if (status) return status;
    status = runTool({"llvm-dis", linked, "-o", textual.u8string()});
    if (status) return status;
    auto source = read(textual);
    for (const auto* name : {"@robix.cleanup.head", "@robix.cleanup.unwinding", "@robix.growth.used", "@robix.trace.head"})
        replace(source, std::string(name) + " = internal thread_local global",
                        std::string(name) + " = internal global");
    // The LLVM interpreter executes one thread, including application TLS.
    source = std::regex_replace(source,
        std::regex(R"((^|\n)(@robix\.data\.[A-Za-z0-9_]+ = (?:(?:internal|dso_local|dllexport) )*)thread_local )"), "$1$2");
    write(textual, interpreterSymbols(source));
    status = runTool({"llvm-link", "--only-needed", textual.u8string(), memory.u8string(), "-o", linked});
    if (status) return status;
    const auto lowered = (work / "Lowered.bc").u8string();
    status = runTool({"opt", "-vectorize-loops=false", "-vectorize-slp=false",
                      "-passes=function(loweratomic),default<O2>", linked, "-o", lowered});
    if (status) return status;
    status = runTool({"llvm-dis", lowered, "-o", textual.u8string()});
    if (status) return status;
    source = read(textual);
    // LLVM's forced interpreter lacks scalar min/max intrinsics introduced by its optimizer.
    for (const auto* sign : {"s", "u"}) {
        for (const auto* operation : {"min", "max"}) {
            const std::string intrinsic = std::string(sign) + operation;
            const std::string predicate = std::string(sign) + (std::string(operation) == "min" ? "lt" : "gt");
            const std::regex declaration("(?:^|\\n)declare (i[0-9]+) @llvm\\." + intrinsic +
                                         "\\.i[0-9]+\\([^\\r\\n]*\\)[^\\r\\n]*");
            source = std::regex_replace(source, declaration,
                "\ndefine $1 @robix.interpreter." + intrinsic + ".$1($1 %left, $1 %right) {\n"
                "  %comparison = icmp " + predicate + " $1 %left, %right\n"
                "  %result = select i1 %comparison, $1 %left, $1 %right\n"
                "  ret $1 %result\n}");
        }
    }
    source = interpreterSymbols(source, true);
    write(textual, source);
    const auto executable = work / "InterpreterReady.ll";
    status = runTool({tool(base, "EmitObject"), "--Interpreter", textual.u8string(), executable.u8string()});
    if (status) return status;
    Arguments run{"lli", "--force-interpreter"};
    if (debug) {
        terminal.diagnostic({robix::Severity::Warning, "Robix", "Interpreter001",
                             "volatile memory tracing can change timing", "Interpreter tracing"});
        run.push_back("--interpreter-print-volatile");
    }
    run.push_back(executable.u8string());
    run.insert(run.end(), programArguments.begin(), programArguments.end());
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&]() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    };
    if (!execution.capture) {
        return runTool(run, output);
    }
    const auto captured = work / "RuntimeOutput.txt";
    status = runTool(run, captured);
    auto programOutput = read(captured);
    if (status && execution.structuredRuntime)
        while (reportRuntime(terminal, programOutput, reportToken)) {}
    unsigned code = 0;
    std::string name, message;
    if (execution.reportExit) {
        const auto prefix = "\nRobixExit:" + reportToken + "\t";
        const auto startRecord = programOutput.rfind(prefix);
        if (startRecord != std::string::npos) {
            auto record = programOutput.substr(startRecord + prefix.size());
            const bool crlf = record.size() >= 2 && record.compare(record.size() - 2, 2, "\r\n") == 0;
            if (!record.empty() && record.back() == '\n') record.resize(record.size() - (crlf ? 2 : 1));
            const auto first = record.find('\t'), second = record.find('\t', first == std::string::npos ? first : first + 1);
            if (second != std::string::npos) {
                const auto parsed = std::from_chars(record.data(), record.data() + first, code);
                if (parsed.ec == std::errc{} && parsed.ptr == record.data() + first &&
                    code == static_cast<unsigned>(status)) {
                    name = record.substr(first + 1, second - first - 1);
                    message = record.substr(second + 1);
                    programOutput.resize(crlf && startRecord &&
                        programOutput[startRecord - 1] == '\r' ? startRecord - 1 : startRecord);
                }
            }
        }
    }
    if (!output.empty()) write(output, programOutput);
    else if (!programOutput.empty()) {
        if (terminal.json()) terminal.event("Output", programOutput);
        else std::cout << programOutput;
    }
    if (!name.empty()) {
        if (execution.machineExit) terminal.exitSummary(code, name, message, execution.timeExit ? elapsed() : -1);
        else {
            std::cout.flush();
            if (terminal.colored()) std::fprintf(stderr, ROBIX_EXIT_COLOR, code ? "\x1b[91m" : "\x1b[92m",
                                                name.c_str(), code, message.c_str());
            else std::fprintf(stderr, ROBIX_EXIT_PLAIN, name.c_str(), code, message.c_str());
            if (execution.timeExit) std::cerr << "Elapsed " << elapsed() << " ms\n";
        }
    }
    return status;
}

} // namespace robix::driver
