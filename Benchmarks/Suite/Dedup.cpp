/* Count of values that differ from the previous one. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0, prev = -1, state = 1;
    for (int i = 0; i < 100000; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        long long value = state % 8;
        if (value != prev) { result++; prev = value; }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}