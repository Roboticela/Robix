/* Integer Monte Carlo hits inside a circle. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long state = 1, result = 0;
    for (int i = 0; i < 200000; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        long long x = state % 1000;
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        long long y = state % 1000;
        if (x * x + y * y <= 1000000) result++;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}