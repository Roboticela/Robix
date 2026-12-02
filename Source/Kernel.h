#ifndef ROBIX_KERNEL_H
#define ROBIX_KERNEL_H

#include <string.h>

/* These names have type, literal, or instruction semantics supplied by the
   compiler. Public APIs, including native-backed APIs, enter lookup through
   ordinary source declarations. There is no fallback to the host library. */
/* Structural words delimit declarations and executable blocks. Modifiers
   such as Infix and Extern are interpreted by declaration parsers. */
static int rx_reserved_word(const char *name) {
    static const char *const words[] = {
        "Class", "Struct", "Interface", "Function", "Var", "Const",
        "Return", "Import", "If", "While", "True", "False", NULL
    };
    for (int index = 0; words[index]; ++index)
        if (!strcmp(name, words[index])) return 1;
    return 0;
}

static const char *rx_kernel_type(const char *name) {
    if (!strcmp(name, "Int32")) return "i32";
    if (!strcmp(name, "Bool")) return "i1";
    if (!strcmp(name, "Ptr")) return "ptr";
    return NULL;
}

/* Keep a reason with each new primitive. Types require representation in
   the verifier and backend. Literal and operation reasons are listed here. */
static const char *rx_primitive_reason(const char *name) {
    static const struct { const char *name; const char *reason; } operations[] = {
        {"True", "construct a Boolean literal"},
        {"False", "construct a Boolean literal"},
        {"Unsafe", "mark the boundary for raw memory operations"},
        {"Load", "read through a raw pointer inside Unsafe"},
        {"Store", "write through a raw pointer inside Unsafe"},
        {"+", "primitive integer addition"},
        {"-", "primitive integer subtraction"},
        {"*", "primitive integer multiplication"},
        {"&", "primitive conjunction"},
        {"|", "primitive disjunction"},
        {"^", "primitive exclusive disjunction"}
    };
    if (rx_kernel_type(name)) return "define a verified native representation";
    for (size_t index = 0; index < sizeof operations / sizeof *operations; ++index)
        if (!strcmp(name, operations[index].name)) return operations[index].reason;
    return NULL;
}

static int rx_kernel_primitive(const char *name) {
    return rx_primitive_reason(name) != NULL;
}

#endif
