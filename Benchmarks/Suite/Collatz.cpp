/* Collatz stopping times, the 3n+1 microbenchmark. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long start = 1; start <= 20000; start++) {
        long long value = start, steps = 0;
        while (value != 1) {
            if ((value & 1) == 0) value /= 2;
            else value = value * 3 + 1;
            steps++;
        }
        result += steps;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}