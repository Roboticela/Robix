#ifndef ROBIX_SECRET_H
#define ROBIX_SECRET_H

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

#ifndef _WIN32
extern char** environ;
#endif

namespace robix {
inline std::string redact(const std::string& text) {
    static const auto secrets = [] {
        std::vector<std::string> values;
        const auto* configured = std::getenv("ROBIX_REDACT");
        const std::string names = "," + std::string(configured ? configured : "") + ",";
#ifdef _WIN32
        auto environment = _environ;
#else
        auto environment = environ;
#endif
        for (auto entry = environment; entry && *entry; ++entry) {
            const std::string item(*entry);
            const auto split = item.find('=');
            if (split == std::string::npos || split == 0 || split + 1 == item.size()) continue;
            auto name = item.substr(0, split);
            bool protectedName = names.find("," + name + ",") != std::string::npos;
            for (auto& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            name = "_" + name + "_";
            for (const char* marker : {"_TOKEN_", "_PASSWORD_", "_PASSPHRASE_", "_SECRET_", "_API_KEY_",
                                       "_APIKEY_", "_ACCESS_KEY_", "_CREDENTIAL_", "_CREDENTIALS_"})
                protectedName = protectedName || name.find(marker) != std::string::npos;
            if (protectedName) values.push_back(item.substr(split + 1));
        }
        std::sort(values.begin(), values.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
        return values;
    }();
    if (secrets.empty()) return text;
    std::string result;
    for (size_t position = 0; position < text.size();) {
        const auto match = std::find_if(secrets.begin(), secrets.end(), [&](const auto& value) {
            return text.compare(position, value.size(), value) == 0;
        });
        if (match == secrets.end()) result += text[position++];
        else { result += "[redacted]"; position += match->size(); }
    }
    return result;
}
}
#endif
