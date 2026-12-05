#ifndef ROBIX_RUNTIME_DIAGNOSTIC_H
#define ROBIX_RUNTIME_DIAGNOSTIC_H

#include <stdint.h>

typedef struct RobixTraceFrame {
    const struct RobixTraceFrame *previous;
    const char *function;
    const char *file;
    uint32_t line;
    uint32_t column;
} RobixTraceFrame;

/* The instantiated functions intentionally accept only compiler metadata.
   A failure never formats values, messages, or addresses from the program. */
static const char *rx_runtime_code(const char *check) {
    if (check[0] == 'U' && check[1] == 'n' && check[2] == 'h') return "Exception004";
    return check[0] == 'P' ? "Panic001" : "Runtime001";
}

#define RX_RUNTIME_RENDER(print) \
    print("%s:%u:%u: fatal [%s] %s (%s)\n", file, line, column, rx_runtime_code(check), \
          check[0] == 'U' && check[1] == 'n' && check[2] == 'h' ? "unhandled exception" : "safety failure", check); \
    for (unsigned depth = 0; frame && depth < 32; ++depth, frame = frame->previous) \
        print("  %s:%u:%u: note in %s\n", frame->file, frame->line, frame->column, frame->function)

#endif
