#include "Diagnostic.h"
#include "ExitCode.h"
#include "Terminal.h"
#include "ToolchainLayout.h"
#include <filesystem>
#include <cctype>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <random>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using Arguments = std::vector<std::string>;

#ifdef _WIN32
static std::wstring quote(const std::string& argument) {
    std::wstring text = fs::path(argument).wstring(), result = L"\"";
    size_t slashes = 0;
    for (const auto ch : text) {
        if (ch == L'\\') { ++slashes; continue; }
        result.append(ch == L'"' ? 2 * slashes + 1 : slashes, L'\\');
        result += ch;
        slashes = 0;
    }
    result.append(2 * slashes, L'\\');
    return result + L"\"";
}
#endif

static int execute(const Arguments& args, const fs::path& errors = {}, const fs::path& output = {}) {
#ifdef _WIN32
    std::wstring command;
    for (const auto& arg : args) {
        if (!command.empty()) command += L' ';
        command += quote(arg);
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    auto redirect = [&](const fs::path& path) {
        if (path.empty()) return INVALID_HANDLE_VALUE;
        return CreateFileW(path.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    };
    const auto err = redirect(errors);
    const auto out = redirect(output);
    const bool valid = (errors.empty() || err != INVALID_HANDLE_VALUE) &&
                       (output.empty() || out != INVALID_HANDLE_VALUE);
    if (!errors.empty() || !output.empty()) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = output.empty() ? GetStdHandle(STD_OUTPUT_HANDLE) : out;
        startup.hStdError = errors.empty() ? GetStdHandle(STD_ERROR_HANDLE) : err;
    }
    PROCESS_INFORMATION process{};
    const auto started = valid && CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr,
                                                  nullptr, &startup, &process);
    const auto failure = GetLastError();
    if (err != INVALID_HANDLE_VALUE) CloseHandle(err);
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started)
        throw std::runtime_error("cannot launch " + args.front() + " (Windows error " +
                                 std::to_string(failure) + ")");
    CloseHandle(process.hThread);
    const auto waited = WaitForSingleObject(process.hProcess, INFINITE);
    DWORD status = 1;
    if (waited == WAIT_OBJECT_0) GetExitCodeProcess(process.hProcess, &status);
    CloseHandle(process.hProcess);
    return static_cast<int>(status);
#else
    std::vector<char*> argv;
    for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);
    const auto child = fork();
    if (child < 0) throw std::runtime_error("cannot start " + args.front());
    if (!child) {
        auto redirect = [](const fs::path& path, int target) {
            if (path.empty()) return;
            const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd < 0 || dup2(fd, target) < 0) _exit(126);
            if (fd != target) close(fd);
        };
        redirect(errors, STDERR_FILENO);
        redirect(output, STDOUT_FILENO);
        execvp(argv[0], argv.data());
        std::cerr << "cannot launch " << args.front() << '\n';
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) == -1)
        if (errno != EINTR) throw std::runtime_error("cannot wait for " + args.front());
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
}

static fs::path toolDirectory(const char* invocation) {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size && size < path.size()) { path.resize(size); return fs::path(path).parent_path(); }
#elif defined(__linux__)
    std::error_code error;
    const auto path = fs::read_symlink("/proc/self/exe", error);
    if (!error) return path.parent_path();
#endif
    return fs::absolute(invocation).parent_path();
}

static std::string tool(const fs::path& base, const char* name) {
    const auto root = robix::installationRoot(base);
    const auto directory = root.empty() ? base : root / "Library" / robix::hostFolder();
#ifdef _WIN32
    return (directory / (std::string(name) + ".exe")).string();
#else
    return (directory / name).string();
#endif
}

class Workspace {
public:
    const fs::path directory;
    Workspace() : directory(create()) {}
    ~Workspace() { std::error_code error; fs::remove_all(directory, error); }
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

private:
    static fs::path create() {
        std::random_device random;
        for (int attempt = 0; attempt < 20; ++attempt) {
            auto candidate = fs::temp_directory_path() / ("Robix-" + std::to_string(random()));
            if (fs::create_directory(candidate)) return candidate;
        }
        throw std::runtime_error("cannot create a temporary workspace");
    }
};

static std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot read " + path.string());
    return {std::istreambuf_iterator<char>(file), {}};
}

static void write(const fs::path& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary);
    file << data;
    file.close();
    if (!file) throw std::runtime_error("cannot write " + path.string());
}

static void replace(std::string& text, const std::string& from, const std::string& to) {
    size_t index = 0;
    while ((index = text.find(from, index)) != std::string::npos) {
        text.replace(index, from.size(), to);
        index += to.size();
    }
}

// LLVM symbols may also appear as bytes inside string literals. Match the
// tokens outside quoted text and preserve the original program data.
static std::string interpreterSymbols(const std::string& code, bool lowerExtrema = false) {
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
            if (lowerExtrema) {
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

static void reportRuntime(const robix::Terminal& terminal, std::string& output) {
    const auto start = output.rfind("\nRobixFatal\t");
    if (start == std::string::npos || output.find("\nRobixTraceEnd\t0", start) == std::string::npos) return;
    std::istringstream trace(output.substr(start + 1));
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
    if (header.size() != 6 || (header[1] != "Runtime001" && header[1] != "Panic001")) return;
    robix::Diagnostic issue{robix::Severity::Fatal, {}, header[1], header[5], "Runtime safety failure"};
    issue.span = location(header, 2);
    while (std::getline(trace, line) && issue.related.size() < 32) {
        const auto frame = fields(line);
        if (frame.size() != 5 || frame.front() != "RobixFrame") break;
        issue.related.push_back({"In " + frame[4], location(frame, 1)});
    }
    terminal.diagnostic(issue);
    output.resize(start);
}

static int interpret(const fs::path& base, const fs::path& work, const fs::path& ir, bool debug,
                     const robix::Terminal& terminal, const fs::path& output = {},
                     int exitReport = -1, bool exitTime = false, const Arguments& programArguments = {}) {
    auto input = read(ir);
    if (input.find("\n; robix.native.hardware") != std::string::npos)
        throw std::runtime_error("hardware operations require native execution");
    const bool structuredRuntime = input.find("\ndeclare void @rx_RobixFatal(") != std::string::npos;
    const std::string exitMarker = "\n; robix.exit.settings ";
    const auto exitPosition = input.find(exitMarker);
    const bool typedExit = exitPosition != std::string::npos;
    unsigned exitSettings = RobixExitAuto;
    if (typedExit)
        std::from_chars(input.data() + exitPosition + exitMarker.size(), input.data() + input.size(), exitSettings);
    const unsigned mode = exitReport < 0 ? (exitSettings & RobixExitModeMask) : static_cast<unsigned>(exitReport);
    const bool reportExit = typedExit && (mode == RobixExitAlways ||
                            (mode == RobixExitAuto && !terminal.json() && terminal.consoleOutput()));
    const bool machineExit = reportExit && terminal.json();
    const bool timeExit = reportExit && (exitTime || (exitSettings & RobixExitTime));
    const bool capture = machineExit || (structuredRuntime && (terminal.json() || !output.empty()));
    fs::path inputPath = ir;
    if (structuredRuntime || typedExit) {
        if (structuredRuntime)
            replace(input, "@rx_RobixFatal", capture ? "@rx_interpreter_record" : "@rx_interpreter_diagnostic");
        if (typedExit) {
            replace(input, "@rx_RobixExit(", !reportExit ? "@rx_interpreter_exit_silent(" :
                    machineExit ? "@rx_interpreter_exit_record(" :
                    terminal.colored() ? "@rx_interpreter_exit_color(" : "@rx_interpreter_exit_plain(");
            replace(input, "@rx_RobixExitStart(", "@rx_interpreter_exit_start(");
        }
        inputPath = work / "Instrumented.ll";
        write(inputPath, input);
    }
    const auto linked = (work / "Program.bc").string();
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
    auto status = runTool({"opt", "-passes=verify", "-disable-output", inputPath.string()});
    if (status) return status;
    status = runTool({"llvm-link", "--only-needed", inputPath.string(), robix::supportFile(base, "Host.ll").string(), "-o", linked});
    if (status) return status;
    status = runTool({"llvm-dis", linked, "-o", textual.string()});
    if (status) return status;
    auto source = read(textual);
    for (const auto* name : {"@robix.cleanup.head", "@robix.growth.used", "@robix.trace.head"})
        replace(source, std::string(name) + " = internal thread_local global",
                        std::string(name) + " = internal global");
    write(textual, interpreterSymbols(source));
    status = runTool({"llvm-link", "--only-needed", textual.string(),
                      robix::supportFile(base, "InterpreterMemory.ll").string(), "-o", linked});
    if (status) return status;
    const auto lowered = (work / "Lowered.bc").string();
    status = runTool({"opt", "-vectorize-loops=false", "-vectorize-slp=false",
                      "-passes=function(loweratomic),default<O2>", linked, "-o", lowered});
    if (status) return status;
    status = runTool({"llvm-dis", lowered, "-o", textual.string()});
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
    const std::regex aggregate(R"((^|\n)([ \t]+)(%[-A-Za-z0-9_.$]+) = insertvalue (%[-A-Za-z0-9_.$]+) \{ ([^{}\r\n]+) \}, ([^\r\n]+))");
    const std::regex scalar(R"((?:i[0-9]+|float|double|ptr) (?:poison|undef|null|true|false|[0-9.eExXa-fA-F+-]+|@[-A-Za-z0-9_.$]+))");
    std::string expanded;
    size_t offset = 0;
    for (std::sregex_iterator iter(source.begin(), source.end(), aggregate), end; iter != end; ++iter) {
        const auto& match = *iter;
        expanded += source.substr(offset, match.position() - offset);
        offset = match.position() + match.length();
        const auto indent = match[2].str(), name = match[3].str(), type = match[4].str();
        std::istringstream fields(match[5].str());
        std::string field, operand = "poison";
        size_t index = 0;
        std::string replacement = match[1].str();
        bool simple = true;
        while (std::getline(fields, field, ',')) {
            field.erase(0, field.find_first_not_of(' '));
            if (!std::regex_match(field, scalar)) { simple = false; break; }
            const auto last = field.rfind(' ');
            if (last != std::string::npos && field.substr(last + 1) != "poison" && field.substr(last + 1) != "undef") {
                const auto temporary = name + ".$literal." + std::to_string(index);
                replacement += indent + temporary + " = insertvalue " + type + " " + operand + ", " + field +
                               ", " + std::to_string(index) + "\n";
                operand = temporary;
            }
            ++index;
        }
        expanded += simple ? replacement + indent + name + " = insertvalue " + type + " " + operand + ", " + match[6].str() :
                             match.str();
    }
    source = expanded + source.substr(offset);
    write(textual, source);
    Arguments run{"lli", "--force-interpreter"};
    if (debug) {
        terminal.diagnostic({robix::Severity::Warning, "Robix", "Interpreter001",
                             "volatile memory tracing can change timing", "Interpreter tracing"});
        run.push_back("--interpreter-print-volatile");
    }
    run.push_back(textual.string());
    run.insert(run.end(), programArguments.begin(), programArguments.end());
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&]() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    };
    if (!capture) {
        status = runTool(run, output);
        if (timeExit) std::cerr << "Elapsed " << elapsed() << " ms\n";
        return status;
    }
    const auto captured = work / "RuntimeOutput.txt";
    status = runTool(run, captured);
    auto programOutput = read(captured);
    if (status) reportRuntime(terminal, programOutput);
    unsigned code = 0;
    std::string name, message;
    if (machineExit) {
        const auto startRecord = programOutput.rfind("\nRobixExit\t");
        if (startRecord != std::string::npos) {
            auto record = programOutput.substr(startRecord + 11);
            while (!record.empty() && (record.back() == '\r' || record.back() == '\n')) record.pop_back();
            const auto first = record.find('\t'), second = record.find('\t', first == std::string::npos ? first : first + 1);
            if (second != std::string::npos) {
                const auto parsed = std::from_chars(record.data(), record.data() + first, code);
                if (parsed.ec == std::errc{} && parsed.ptr == record.data() + first &&
                    code == static_cast<unsigned>(status)) {
                    name = record.substr(first + 1, second - first - 1);
                    message = record.substr(second + 1);
                    programOutput.resize(startRecord &&
                        programOutput[startRecord - 1] == '\r' ? startRecord - 1 : startRecord);
                }
            }
        }
    }
    if (!output.empty()) write(output, programOutput);
    else if (!programOutput.empty()) terminal.event("Output", programOutput);
    if (!name.empty()) terminal.exitSummary(code, name, message, timeExit ? elapsed() : -1);
    return status;
}

struct Options {
    bool verify = false, debug = false, script = false, report = false, strict = false, runIR = false;
    bool json = false, version = false, trustIR = false;
    bool freestanding = false, warnRawExit = false, exitTime = false;
    bool interactiveSource = false;
    int exitReport = -1;
    std::string color = "Auto";
    fs::path packages;
    std::string emit = "Executable", cpu = "Generic", budget, entryPoint, runtime, allocator;
    Arguments trustedPackages;
    Arguments positional;
    Arguments programArguments;
};

static int generate(const fs::path& base, const fs::path& source, const fs::path& ir,
                    const Options& options, bool library = false,
                    const robix::Terminal* terminal = nullptr, std::string* inspection = nullptr,
                    const std::string& inspectedBinding = {}) {
    Arguments command{tool(base, "Seed")};
    if (library) command.push_back("--Library");
    if (options.script) command.push_back("--Script");
    if (options.freestanding) command.push_back("--Freestanding");
    if (!options.allocator.empty()) {
        command.push_back("--AllocatorMode");
        command.push_back(options.allocator);
    }
    if (options.report) command.push_back("--MemoryReport");
    if (options.strict) command.push_back("--StrictGrowth");
    if (!options.budget.empty()) {
        command.push_back("--StackBudget");
        command.push_back(options.budget);
    }
    if (!options.packages.empty()) {
        command.push_back("--PackageRoot");
        command.push_back(options.packages.string());
    }
    if (options.interactiveSource) command.push_back("--InteractiveSource");
    if (inspection) {
        command.push_back("--InspectSession");
        command.push_back(inspectedBinding);
    }
    if (terminal) command.push_back("--DiagnosticRecords");
    if (terminal && !library && !options.verify && options.emit == "Executable")
        command.push_back("--RuntimeDiagnostics");
    if (options.warnRawExit) command.push_back("--WarnRawExit");
    const unsigned exitSettings = (options.exitReport < 0 ? RobixExitAuto : options.exitReport) |
        (options.exitTime ? RobixExitTime : 0) |
        (options.color == "Always" ? RobixExitColorAlways : options.color == "Never" ? RobixExitColorNever : 0);
    if (exitSettings) {
        command.push_back("--ExitSettings");
        command.push_back(std::to_string(exitSettings));
    }
    for (const auto& name : options.trustedPackages) {
        command.push_back("--TrustPackage");
        command.push_back(name);
    }
    command.push_back(source.string());
    command.push_back(ir.string());
    if (!terminal) return execute(command);
    const auto messages = ir.parent_path() / "Diagnostics.txt";
    const auto status = execute(command, messages);
    std::istringstream input(read(messages));
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (inspection && line.rfind("SessionType ", 0) == 0) *inspection = line.substr(12);
        else terminal->diagnostic(line);
    }
    return status;
}

#include "Repl.h"

static int repl(const fs::path& base, Options options, robix::Terminal& terminal) {
    Workspace work;
    options.interactiveSource = true;
    if (options.packages.empty()) options.packages = fs::current_path() / "Packages";
    return InteractiveSession(base, work.directory, options, terminal).run();
}

int main(int argc, char** argv) {
#ifdef ROBIX_COMPILER_TOOL
    constexpr bool compiler = true;
#else
    constexpr bool compiler = false;
#endif
    const auto label = compiler ? "Robixc" : "Robix";
    Options options;
    options.warnRawExit = compiler;
    try {
        for (int index = 1; index < argc; ++index) {
            const std::string argument = argv[index];
            if (!compiler && argument == "--") {
                while (++index < argc) options.programArguments.emplace_back(argv[index]);
                break;
            }
            auto parameter = [&]() {
                if (++index >= argc) throw std::runtime_error(argument + " requires a value");
                return std::string(argv[index]);
            };
            if (argument == "--Help" || argument == "--help") {
                std::cout << (compiler ? "Robixc source.rx [output] [--Verify] [--Emit Executable|Object|IR] [--Cpu Generic|Native] [--Freestanding] [--EntryPoint symbol]\n" :
                                       "Robix [source.rx] [--Verify] [--Debug] [-- application-arguments]\n")
                          << "Common flags: --Script --StrictGrowth --StackBudget bytes --MemoryReport --Color Auto|Always|Never --Json --Version\n"
                          << "Exit reporting: --ExitReport Auto|Always|Never --ExitTime\n";
                std::cout << "Package options: --PackageRoot directory --TrustPackage qualified.name\n";
                std::cout << "Allocation options: --Allocator System|None|External\n";
                if (compiler) std::cout << "Runtime options: --Runtime Hosted|Freestanding\n";
                return 0;
            }
            if (argument == "--Color") options.color = parameter();
            else if (argument == "--ExitReport") {
                const auto mode = parameter();
                if (mode == "Auto") options.exitReport = RobixExitAuto;
                else if (mode == "Always") options.exitReport = RobixExitAlways;
                else if (mode == "Never") options.exitReport = RobixExitNever;
                else throw std::runtime_error("ExitReport must be Auto, Always or Never");
            }
            else if (argument == "--ExitTime") options.exitTime = true;
            else if (argument == "--TrustPackage") options.trustedPackages.push_back(parameter());
            else if (argument == "--PackageRoot") options.packages = parameter();
            else if (argument == "--Allocator") options.allocator = parameter();
            else if (compiler && argument == "--Runtime") options.runtime = parameter();
            else if (argument == "--Json") options.json = true;
            else if (argument == "--Version") options.version = true;
            else if (argument == "--Verify") options.verify = true;
            else if (argument == "--Script") options.script = true;
            else if (argument == "--MemoryReport") options.report = true;
            else if (argument == "--StrictGrowth") options.strict = true;
            else if (argument == "--StackBudget") options.budget = parameter();
            else if (compiler && argument == "--Emit") options.emit = parameter();
            else if (compiler && argument == "--Cpu") options.cpu = parameter();
            else if (compiler && argument == "--Freestanding") options.freestanding = true;
            else if (compiler && argument == "--EntryPoint") options.entryPoint = parameter();
            else if (!compiler && argument == "--Debug") options.debug = true;
            else if (!compiler && argument == "--RunIR") options.runIR = true;
            else if (!compiler && argument == "--TrustIR") options.trustIR = true;
            else if (argument.rfind("--", 0) == 0)
                throw std::runtime_error("unknown option " + argument.substr(0, argument.find('=')));
            else options.positional.push_back(argument);
        }
        if (options.color != "Auto" && options.color != "Always" && options.color != "Never")
            throw std::runtime_error("Color must be Auto, Always or Never");
        if (!options.runtime.empty() && options.runtime != "Hosted" && options.runtime != "Freestanding")
            throw std::runtime_error("Runtime must be Hosted or Freestanding");
        if (options.freestanding && options.runtime == "Hosted")
            throw std::runtime_error("Hosted Runtime conflicts with Freestanding");
        options.freestanding = options.freestanding || options.runtime == "Freestanding";
        if (!options.allocator.empty() && options.allocator != "System" && options.allocator != "None" && options.allocator != "External")
            throw std::runtime_error("Allocator must be System, None or External");
        if (options.freestanding && options.allocator == "System")
            throw std::runtime_error("System Allocator requires a Hosted Runtime");
        robix::Terminal terminal(options.color, options.json);
        if (options.version) { terminal.banner(label, platformName()); return 0; }
        const auto base = toolDirectory(argv[0]);
        if (!compiler && options.positional.empty() && !options.verify && !options.script && !options.runIR)
            return repl(base, options, terminal);
        if (options.positional.empty() || options.positional.size() > (compiler && !options.verify ? 2u : 1u))
            throw std::runtime_error("expected a source file and, for compilation, an optional output");
        const fs::path source = options.positional.front();
        Workspace work;
        const auto ir = work.directory / "Module.ll";
        if (options.runIR) {
            if (!options.trustIR) throw std::runtime_error("RunIR requires --TrustIR for reviewed LLVM IR");
            if (source.extension() != ".ll" || options.verify || options.script || options.strict ||
                options.report || !options.budget.empty() || !options.trustedPackages.empty() || !options.packages.empty() ||
                !options.allocator.empty())
                throw std::runtime_error("RunIR requires preverified .ll input and execution options only");
            return interpret(base, work.directory, source, options.debug, terminal, {}, options.exitReport, options.exitTime, options.programArguments);
        }
        if (options.trustIR) throw std::runtime_error("TrustIR requires --RunIR");
        if (options.cpu != "Generic" && options.cpu != "Native")
            throw std::runtime_error("Cpu must be Generic or Native");
        if (options.emit != "Executable" && options.emit != "Object" && options.emit != "IR")
            throw std::runtime_error("Emit must be Executable, Object or IR");
        if (!options.entryPoint.empty() &&
            (!options.freestanding || options.emit != "Executable" ||
             options.entryPoint.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.$") != std::string::npos ||
             std::isdigit(static_cast<unsigned char>(options.entryPoint.front()))))
            throw std::runtime_error("EntryPoint requires a valid symbol and freestanding executable output");
        const auto filename = source.filename().string();
        if (compiler && !options.verify && filename.size() > 8 &&
            filename.compare(filename.size() - 8, 8, ".test.rx") == 0) {
            terminal.diagnostic({robix::Severity::Error, label, "Unit003",
                                 "use the test runner for .test.rx sources; tests are excluded from production artifacts",
                                 "Test source cannot be compiled as an artifact"});
            return 1;
        }
        if (options.freestanding && options.emit == "Executable" && !options.verify && options.entryPoint.empty())
            throw std::runtime_error("freestanding executable output requires --EntryPoint");
        auto status = generate(base, source, ir, options,
            options.verify || options.emit == "Object" || options.freestanding, &terminal);
        if (status) return status;
        if (options.verify || compiler) {
            const auto errors = work.directory / "VerifierDiagnostics.txt";
            status = execute({"opt", "-passes=verify", "-disable-output", ir.string()}, errors);
            if (status) terminal.diagnostic({robix::Severity::Fatal, label, "Internal003",
                                            "LLVM rejected compiler-generated IR", "IR verification failed"});
            if (options.verify || status) return status;
        }
        const std::string nativeLibraryPrefix = "; robix.native.library ";
        const auto module = read(ir);
        std::vector<fs::path> nativeLibraries;
        std::istringstream lines(module);
        for (std::string line; std::getline(lines, line); ) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind(nativeLibraryPrefix, 0) != 0) continue;
            const auto name = line.substr(nativeLibraryPrefix.size());
            const fs::path file(name);
            if (file != file.filename() || (file.extension() != ".a" && file.extension() != ".lib"))
                throw std::runtime_error("invalid native archive in generated IR");
            nativeLibraries.push_back(fs::absolute(source.parent_path() / file));
        }
        if (!compiler) {
            if (!nativeLibraries.empty()) throw std::runtime_error("NativeLibrary archives require compiled execution");
            return interpret(base, work.directory, ir, options.debug, terminal, {}, options.exitReport, options.exitTime, options.programArguments);
        }

        const auto suffix = options.emit == "IR" ? ".ll" : options.emit == "Object" ? ".o" :
#ifdef _WIN32
                            ".exe";
#else
                            "";
#endif
        fs::path output = options.positional.size() == 2 ? fs::path(options.positional[1]) :
                          source.parent_path() / "Build" / (source.stem().string() + "-" + robix::hostFolder() + suffix);
        const auto installation = robix::installationRoot(base);
        if (!installation.empty()) {
            const auto relative = fs::weakly_canonical(fs::absolute(output)).lexically_relative(fs::canonical(installation));
            if (!relative.empty() && *relative.begin() != "..")
                throw std::runtime_error("write project output outside the Robix installation");
        }
        if (options.positional.size() == 1) fs::create_directories(output.parent_path());
        const auto extension = output.extension().string();
        if ((options.emit == "IR" && extension != ".ll") ||
            (options.emit == "Object" && extension != ".o" && extension != ".obj") ||
            (options.emit == "Executable" && extension != "" && extension != ".exe" &&
             extension != ".out" && extension != ".elf"))
            throw std::runtime_error("output extension does not match the selected format");
        if (fs::is_symlink(output) || (fs::exists(output) && fs::hard_link_count(output) > 1))
            throw std::runtime_error("refusing to overwrite linked output");
        if (options.emit == "IR") { write(output, read(ir)); return 0; }
        if (read(ir).find("\n; robix.packages") != std::string::npos) {
            const auto pruned = work.directory / "Pruned.ll";
            status = execute({"opt", "-passes=globaldce", "-S", ir.string(), "-o", pruned.string()});
            if (status) return status;
            write(ir, read(pruned));
        }
        const auto obj = work.directory / "Module.o";
        status = execute({tool(base, "EmitObject"), ir.string(), obj.string(), "Default", options.cpu});
        if (status) return status;
        if (options.emit == "Object") {
            fs::copy_file(obj, output, fs::copy_options::overwrite_existing);
            return 0;
        }
        Arguments link{"clang", obj.string()};
        if (!options.freestanding) link.push_back(robix::supportFile(base, "Host.o").string());
        for (const auto& library : nativeLibraries) link.push_back(library.string());
#ifdef _WIN32
        link.insert(link.end(), {"-fuse-ld=lld", "-Wl,/Brepro"});
#endif
        if (options.freestanding) {
            link.push_back("-nostdlib");
#ifdef _WIN32
            link.insert(link.end(), {"-Wl,/entry:" + options.entryPoint, "-Wl,/subsystem:console", "-Wl,/nodefaultlib"});
#else
            link.insert(link.end(), {"-static", "-Xlinker", "-e", "-Xlinker", options.entryPoint});
#endif
        }
        const auto artifact = work.directory / ("Program" + std::string(suffix));
        link.insert(link.end(), {"-o", artifact.string()});
        status = execute(link);
        if (!status) fs::copy_file(artifact, output, fs::copy_options::overwrite_existing);
        return status;
    } catch (const std::exception& error) {
        robix::Terminal(options.color, options.json).diagnostic(
            {robix::Severity::Error, label, "Tool001", error.what(), "Tool invocation failed"});
        return 1;
    }
}
