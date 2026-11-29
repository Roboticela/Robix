/* Richards-style task queue of four counters. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long tasks[4] = {0, 0, 0, 0};
    long long result = 0;
    for (long long i = 1; i <= 200000; i++) {
        int id = (int)(i % 4);
        tasks[id] += 1;
        result += tasks[id];
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}