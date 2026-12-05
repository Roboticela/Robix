#include "Architecture/HostTarget.h"
#include "ToolSupport.h"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#if defined(__linux__)
#include <sys/utsname.h>
#endif
#include <unistd.h>
#endif

using namespace robix::driver;

#ifdef _WIN32
static std::wstring quote(const std::string& argument) {
    std::wstring text = fs::u8path(argument).wstring(), result = L"\"";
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

int robix::driver::execute(const Arguments& args, const fs::path& errors, const fs::path& output) {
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
    DWORD status = 0;
    const auto exited = waited == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &status);
    const auto statusError = exited ? ERROR_SUCCESS : GetLastError();
    CloseHandle(process.hProcess);
    if (!exited)
        throw std::runtime_error("cannot read exit status from " + args.front() + " (Windows error " +
                                 std::to_string(statusError) + ")");
    static_assert(sizeof(int) == sizeof(DWORD), "Win32 process status requires a 32-bit int");
    int result;
    std::memcpy(&result, &status, sizeof(result));
    return result;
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

fs::path robix::driver::toolDirectory(const char* invocation) {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size && size < path.size()) { path.resize(size); return fs::canonical(fs::path(path)).parent_path(); }
#elif defined(__linux__)
    std::error_code error;
    const auto path = fs::read_symlink("/proc/self/exe", error);
    if (!error) return fs::canonical(path).parent_path();
#endif
    return fs::absolute(fs::u8path(invocation)).parent_path();
}

std::string robix::driver::platformName() {
    return ROBIX_HOST_SYSTEM ROBIX_HOST_DISPLAY_ARCH;
}

const char* robix::driver::hostArchitecture() {
#ifdef _WIN32
    using QueryMachine = BOOL (WINAPI *)(HANDLE, USHORT*, USHORT*);
    const auto query = reinterpret_cast<QueryMachine>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2"));
    USHORT process = 0, machine = 0;
    if (query && query(GetCurrentProcess(), &process, &machine)) {
        switch (machine) {
            case IMAGE_FILE_MACHINE_AMD64: return "X64";
            case IMAGE_FILE_MACHINE_ARM64: return "ARM64";
            case IMAGE_FILE_MACHINE_I386: return "X86";
            default: return "Unknown";
        }
    }
    SYSTEM_INFO system{};
    GetNativeSystemInfo(&system);
    switch (system.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: return "X64";
        case PROCESSOR_ARCHITECTURE_ARM64: return "ARM64";
        case PROCESSOR_ARCHITECTURE_INTEL: return "X86";
        default: return "Unknown";
    }
#elif defined(__linux__)
    utsname name{};
    if (!uname(&name)) {
        const std::string_view machine = name.machine;
        if (machine == "x86_64") return "X64";
        if (machine == "aarch64") return "ARM64";
        if (machine == "i386" || machine == "i686") return "X86";
    }
#endif
    return "Unknown";
}
