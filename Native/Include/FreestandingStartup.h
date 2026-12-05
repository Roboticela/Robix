#ifndef ROBIX_FREESTANDING_STARTUP_H
#define ROBIX_FREESTANDING_STARTUP_H

#include <stddef.h>

/* Call after establishing the target ABI stack and before calling Robix.
   Load and run regions must be disjoint or have the same start address. */
static inline void rx_freestanding_copy(volatile unsigned char *run,
                                        const volatile unsigned char *load, size_t count) {
    if (run == load) return;
    while (count--) *run++ = *load++;
}

static inline void rx_freestanding_zero(volatile unsigned char *run, size_t count) {
    while (count--) *run++ = 0;
}

#endif
