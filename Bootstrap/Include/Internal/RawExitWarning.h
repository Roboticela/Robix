#ifndef ROBIX_RAW_EXIT_WARNING_H
#define ROBIX_RAW_EXIT_WARNING_H

#include "Diagnostic.h"

namespace robix {
inline Diagnostic rawExitWarning(const SourceSpan& site) {
    Diagnostic issue{Severity::Warning, {}, "Exit001", "hosted application returns an Int32 status",
                     "Raw application exit status"};
    issue.span = site;
    issue.suggestion = "Return ExitCode from Main and use a named status from Robix.Core or an ExitCatalog.";
    return issue;
}
}

#endif
