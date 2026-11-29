/* Histogram of a linear congruential stream. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long bins[256];
    for (int i = 0; i < 256; i++) bins[i] = 0;
    long long state = 1;
    for (int i = 0; i < 200000; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        bins[state & 255]++;
    }
    long long result = 0;
    for (int i = 0; i < 256; i++) result += bins[i] * (i + 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}