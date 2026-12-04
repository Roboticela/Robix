#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern uint32_t robix_mix(uint32_t, uint32_t) __asm__("Robix.Mix");
extern uint32_t c_mix(uint32_t, uint32_t);
typedef uint32_t (*operation)(uint32_t, uint32_t);

static double measure(operation mix, uint32_t count, uint32_t *checksum) {
    uint32_t state = 19, sum = 0;
    const clock_t start = clock();
    for (uint32_t index = 0; index < count; ++index) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        sum += mix(state, index);
    }
    const clock_t end = clock();
    *checksum = sum;
    return start == (clock_t)-1 || end == (clock_t)-1 ? -1.0 :
           1.0e9 * (double)(end - start) / CLOCKS_PER_SEC / count;
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    const uint32_t count = (uint32_t)strtoul(argv[1], 0, 10);
    const int rounds = atoi(argv[2]);
    uint32_t a, b;
    measure(c_mix, count, &a);
    measure(robix_mix, count, &b);
    if (a != b) return 2;
    for (int round = 0; round < rounds; ++round) {
        double c_time, robix_time;
        if (round & 1) {
            c_time = measure(c_mix, count, &a);
            robix_time = measure(robix_mix, count, &b);
        } else {
            robix_time = measure(robix_mix, count, &b);
            c_time = measure(c_mix, count, &a);
        }
        if (a != b || c_time < 0 || robix_time < 0) return 2;
        printf("%.6f %.6f %" PRIu32 "\n", c_time, robix_time, a);
    }
    return 0;
}
