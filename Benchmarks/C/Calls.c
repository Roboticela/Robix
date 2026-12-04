#include <stdint.h>

static uint32_t first(uint32_t a, uint32_t b) { return (a & b) ^ a; }
static uint32_t second(uint32_t a, uint32_t b) { return (a | b) & (b ^ UINT32_C(0x5555)); }

uint32_t c_mix(uint32_t a, uint32_t b) {
    return first(a, b) ^ second(a, b);
}
