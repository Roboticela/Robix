#ifndef ROBIX_TERMINAL_H
#define ROBIX_TERMINAL_H

#include "Diagnostic.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include "ToolVersion.h"
#include "Architecture/HostTarget.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace robix {

class Terminal {
    bool color_;
    bool errorColor_;
    bool interactive_;
    bool consoleOutput_;
    bool json_;
    std::vector<std::string> history_;

#ifdef _WIN32
    static bool console(DWORD device) {
        DWORD mode;
        return GetConsoleMode(GetStdHandle(device), &mode) != 0;
    }
    static void enableColor(DWORD device) {
        const auto handle = GetStdHandle(device);
        DWORD mode;
        if (GetConsoleMode(handle, &mode))
            SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif

    static bool word(char ch) {
        return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_';
    }

    static std::string ansi(const std::string& text, const char* color) {
        return "\x1b[" + std::string(color) + "m" + text + "\x1b[0m";
    }

    std::string rainbow(const std::string& text) const {
        if (!color_) return text;
        const char* colors[] = {"91", "93", "92", "96", "94", "95"};
        std::string result;
        for (size_t index = 0; index < text.size(); ++index)
            result += paint(text.substr(index, 1), colors[index % 6]);
        return result;
    }

    std::string highlight(const std::string& line, const std::vector<std::string>& words) const {
        if (!color_) return line;
        std::string result;
        for (size_t i = 0; i < line.size();) {
            const auto start = i;
            const char ch = line[i++];
            if (ch == '"' || ch == 39) {
                while (i < line.size() && line[i++] != ch) {}
                result += paint(line.substr(start, i - start), "33");
            } else if (word(ch) || (ch == ':' && start == 0)) {
                while (i < line.size() && word(line[i])) ++i;
                auto token = line.substr(start, i - start);
                result += std::find(words.begin(), words.end(), token) != words.end() ? paint(token, "36") :
                          std::isdigit(static_cast<unsigned char>(ch)) ? paint(token, "93") : token;
            } else result += ch;
        }
        return result;
    }

    enum Key { EndInput = -1, Left = 256, Right, Up, Down, Home, End, Delete };

    class InputMode {
#ifdef _WIN32
        HANDLE input_ = GetStdHandle(STD_INPUT_HANDLE);
        DWORD previous_{};
        bool changed_ = false;
#else
        termios previous_{};
        bool changed_ = false;
#endif
    public:
        InputMode() {
#ifdef _WIN32
            if (GetConsoleMode(input_, &previous_))
                changed_ = SetConsoleMode(input_, previous_ & ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT |
                                                               ENABLE_PROCESSED_INPUT)) != 0;
#else
            if (tcgetattr(STDIN_FILENO, &previous_) == 0) {
                auto mode = previous_;
                mode.c_lflag &= ~(ICANON | ECHO | ISIG);
                mode.c_cc[VMIN] = 1; mode.c_cc[VTIME] = 0;
                changed_ = tcsetattr(STDIN_FILENO, TCSANOW, &mode) == 0;
            }
#endif
        }
        ~InputMode() {
#ifdef _WIN32
            if (changed_) SetConsoleMode(input_, previous_);
#else
            if (changed_) tcsetattr(STDIN_FILENO, TCSANOW, &previous_);
#endif
        }
        bool active() const { return changed_; }
    };

    static int key() {
#ifdef _WIN32
        INPUT_RECORD event;
        DWORD read;
        const auto input = GetStdHandle(STD_INPUT_HANDLE);
        while (ReadConsoleInputW(input, &event, 1, &read) && read) {
            if (event.EventType != KEY_EVENT || !event.Event.KeyEvent.bKeyDown) continue;
            const auto& entry = event.Event.KeyEvent;
            if ((entry.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) &&
                entry.wVirtualKeyCode == 'C') return 3;
            switch (entry.wVirtualKeyCode) {
                case VK_LEFT: return Left; case VK_RIGHT: return Right;
                case VK_UP: return Up; case VK_DOWN: return Down;
                case VK_HOME: return Home; case VK_END: return End;
                case VK_DELETE: return Delete;
            }
            if (entry.uChar.UnicodeChar > 0 && entry.uChar.UnicodeChar < 128)
                return entry.uChar.UnicodeChar;
        }
        return EndInput;
#else
        unsigned char ch;
        if (::read(STDIN_FILENO, &ch, 1) != 1) return EndInput;
        if (ch != 27) return ch;
        auto next = [&]() -> int {
            pollfd input{STDIN_FILENO, POLLIN, 0};
            return poll(&input, 1, 50) == 1 && ::read(STDIN_FILENO, &ch, 1) == 1 ? ch : 0;
        };
        if (next() != '[') return 0;
        switch (next()) {
            case 'A': return Up; case 'B': return Down; case 'C': return Right; case 'D': return Left;
            case 'H': return Home; case 'F': return End;
            case '3': if (next() == '~') return Delete;
        }
        return 0;
#endif
    }

public:
    Terminal(const std::string& mode, bool json) : json_(json) {
#ifdef _WIN32
        const bool output = console(STD_OUTPUT_HANDLE);
        const bool errors = console(STD_ERROR_HANDLE);
        interactive_ = console(STD_INPUT_HANDLE) && output;
#else
        const bool output = isatty(STDOUT_FILENO);
        const bool errors = isatty(STDERR_FILENO);
        interactive_ = isatty(STDIN_FILENO) && output;
#endif
        consoleOutput_ = output && errors;
        const bool autoColor = !json && mode == "Auto" && !std::getenv("NO_COLOR");
        const bool forceColor = !json && mode == "Always";
        color_ = forceColor || (autoColor && output);
        errorColor_ = forceColor || (autoColor && errors);
#ifdef _WIN32
        if (color_) enableColor(STD_OUTPUT_HANDLE);
        if (errorColor_) enableColor(STD_ERROR_HANDLE);
#endif
    }

    bool json() const { return json_; }
    bool colored() const { return color_; }
    bool consoleOutput() const { return consoleOutput_; }
    bool interactive() const { return interactive_ && !json_; }
    std::string paint(const std::string& text, const char* color) const {
        return color_ ? ansi(text, color) : text;
    }

    void banner(const std::string& name, const std::string& platform) const {
        if (json_) {
            std::cout << "{\"Event\":\"Version\",\"Tool\":" << jsonString(name)
                      << ",\"Version\":" << jsonString(toolRelease)
                      << ",\"LanguageEdition\":" << jsonString(toolEdition)
                      << ",\"Platform\":" << jsonString(platform)
                      << ",\"Target\":" << jsonString(ROBIX_HOST_FOLDER)
                      << ",\"HostSystem\":" << jsonString(ROBIX_HOST_SYSTEM)
                      << ",\"HostArchitecture\":" << jsonString(robix::driver::hostArchitecture())
                      << ",\"ProcessArchitecture\":" << jsonString(ROBIX_HOST_ARCHITECTURE)
                      << ",\"ToolchainRelease\":" << jsonString(toolRelease)
                      << ",\"ReleaseChannel\":" << jsonString(toolReleaseChannel)
                      << ",\"ManifestSchema\":" << jsonString(toolManifestSchema)
                      << ",\"BootstrapAbi\":" << jsonString(toolBootstrapAbi)
                      << ",\"RuntimeAbi\":" << jsonString(toolRuntimeAbi)
                      << ",\"LLVMVersion\":" << jsonString(toolLLVMVersion) << "}\n";
            return;
        }
        std::cout << rainbow(name) << " " << paint(toolRelease, "93")
                  << " (" << toolReleaseChannel << ", Edition " << toolEdition << ")"
                  << " " << paint(platform, "96") << '\n'
                  << rainbow(std::string(18, '-')) << '\n';
    }

    void sessionBanner() const {
        const std::string architecture = ROBIX_HOST_ARCHITECTURE;
        const auto platform = std::string(ROBIX_HOST_SYSTEM) + " " + (architecture == "X64" ? "x64" : architecture);
        const auto divider = rainbow(std::string(42, '='));
        std::cout << divider << '\n'
                  << "  " << rainbow("Robix") << "   " << paint(toolRelease, "93")
                  << "   " << paint(platform, "96") << '\n'
                  << divider << '\n'
                  << "  Enter a statement and press Enter to run it.\n"
                  << "  " << paint("An open brace continues on the next line. Those lines start with ", "90")
                  << paint(".", "95") << '\n'
                  << "  " << paint(":Help", "96") << paint(" lists the session commands.   ", "90")
                  << paint(":Exit", "93") << paint(" leaves.", "90") << '\n';
    }

    void diagnostic(const Diagnostic& issue) const {
        issue.print(std::cerr, json_, errorColor_);
    }

    void diagnostic(const std::string& line, bool failed = false) const {
        Diagnostic issue{};
        if (Diagnostic::fromRecord(line, issue)) return diagnostic(issue);
        if (!json_ && !failed) { std::cerr << redact(line) << '\n'; return; }
        diagnostic({failed ? Severity::Error : Severity::Information, {},
                    failed ? "Tool002" : "", line});
    }

    void event(const std::string& name, const std::string& value) const {
        if (json_) std::cout << "{\"Event\":" << jsonString(name) << ",\"Value\":"
                            << jsonString(redact(value)) << "}\n";
        else std::cout << paint(redact(value), "92") << '\n';
    }

    void exitSummary(unsigned code, const std::string& name, const std::string& message, long long elapsed) const {
        std::cout << "{\"Event\":\"Exit\",\"Code\":" << code << ",\"Name\":" << jsonString(redact(name))
                  << ",\"Message\":" << jsonString(redact(message));
        if (elapsed >= 0) std::cout << ",\"ElapsedMilliseconds\":" << elapsed;
        std::cout << "}\n";
    }

    enum class Input { Line, Cancel, End };
    Input line(bool continuation, const std::vector<std::string>& words, std::string& text) {
        const auto prompt = paint(continuation ? ". " : "> ", continuation ? "95" : "92");
        if (!interactive()) {
            if (!json_) std::cout << prompt << std::flush;
            return std::getline(std::cin, text) ? Input::Line : Input::End;
        }
        InputMode mode;
        std::cout << prompt << std::flush;
        if (!mode.active()) return std::getline(std::cin, text) ? Input::Line : Input::End;
        text.clear();
        size_t cursor = 0, displayed = 0, history = history_.size();
        std::string draft;
        for (;;) {
            const int input = key();
            if (input == EndInput || (input == 4 && text.empty())) return Input::End;
            if (input == 3) { std::cout << "^C\n"; return Input::Cancel; }
            if (input == '\r' || input == '\n') {
                std::cout << '\n';
                if (!text.empty() && (history_.empty() || history_.back() != text)) {
                    if (history_.size() == 256) history_.erase(history_.begin());
                    history_.push_back(text);
                }
                return Input::Line;
            }
            if ((input == 8 || input == 127) && cursor) text.erase(--cursor, 1);
            else if (input == Delete && cursor < text.size()) text.erase(cursor, 1);
            else if (input == Left && cursor) --cursor;
            else if (input == Right && cursor < text.size()) ++cursor;
            else if (input == Home) cursor = 0;
            else if (input == End) cursor = text.size();
            else if (input == Up && history) {
                if (history == history_.size()) draft = text;
                text = history_[--history]; cursor = text.size();
            } else if (input == Down && history < history_.size()) {
                ++history;
                text = history == history_.size() ? draft : history_[history];
                cursor = text.size();
            } else if (input == '\t') {
                size_t start = cursor;
                while (start && word(text[start-1])) --start;
                if (start == 1 && text.front() == ':') --start;
                const auto prefix = text.substr(start, cursor-start);
                std::string match;
                for (const auto& candidate : words) {
                    if (prefix.empty() || candidate.rfind(prefix, 0)) continue;
                    if (match.empty()) match = candidate;
                    else {
                        size_t same = 0;
                        while (same < match.size() && same < candidate.size() && match[same] == candidate[same]) ++same;
                        match.resize(same);
                    }
                }
                if (match.size() > prefix.size()) {
                    size_t end = cursor;
                    while (end < text.size() && word(text[end])) ++end;
                    text.replace(start, end-start, match);
                    cursor = start + match.size();
                }
            } else if (input >= 32 && input < 127) text.insert(cursor++, 1, static_cast<char>(input));
            const auto clear = displayed > text.size() ? displayed - text.size() : 0;
            std::cout << '\r' << prompt << highlight(text, words) << std::string(clear, ' ')
                      << std::string(text.size() - cursor + clear, '\b') << std::flush;
            displayed = text.size();
        }
    }
};

}
#endif
