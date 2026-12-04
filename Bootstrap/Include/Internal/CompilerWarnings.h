#ifndef ROBIX_COMPILER_WARNINGS_H
#define ROBIX_COMPILER_WARNINGS_H

#include <string_view>

namespace robix::driver {
inline bool enableRawExitWarning(bool requested, bool freestanding, std::string_view emit) {
    return requested && !freestanding && (emit == "Executable" || emit == "IR");
}
}

#endif
