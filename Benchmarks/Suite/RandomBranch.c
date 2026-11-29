/* Data-dependent branch from a linear congruential bit. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long state = 1, result = 0;
    for (int i = 0; i < 300000; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        if (state & 1) result += 1;
        else result += 2;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}