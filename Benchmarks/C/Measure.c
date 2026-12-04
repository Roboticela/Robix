#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

extern uint32_t robix_mix(uint32_t, uint32_t) __asm__("Robix.Mix");
extern uint32_t c_mix(uint32_t, uint32_t);
typedef uint32_t (*operation)(uint32_t, uint32_t);

static double monotonic_seconds(void) {
#ifdef _WIN32
    LARGE_INTEGER frequency, sample;
    if (!QueryPerformanceFrequency(&frequency) || !QueryPerformanceCounter(&sample)) return -1.0;
    return (double)sample.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec sample;
    if (clock_gettime(CLOCK_MONOTONIC, &sample) != 0) return -1.0;
    return sample.tv_sec + sample.tv_nsec / 1.0e9;
#endif
}

static double measure(operation mix, uint32_t count, uint32_t *checksum) {
    uint32_t state = 19, sum = 0;
    const double start = monotonic_seconds();
    for (uint32_t index = 0; index < count; ++index) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        sum += mix(state, index);
    }
    const double end = monotonic_seconds();
    *checksum = sum;
    return start < 0.0 || end < start ? -1.0 : 1.0e9 * (end - start) / count;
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
