/* Project Euler 14, the longest Collatz chain under 50000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long best = 0, result = 0;
    for (long long start = 1; start <= 50000; start++) {
        long long value = start, steps = 0;
        while (value != 1) {
            if ((value & 1) == 0) value /= 2;
            else value = value * 3 + 1;
            steps++;
        }
        if (steps > best) { best = steps; result = start; }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}