/* xorshift32 summed over a long stream. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long state = 2463534242LL;
    long long result = 0;
    for (int i = 0; i < 200000; i++) {
        state = (state ^ ((state << 13) & 4294967295LL)) & 4294967295LL;
        state = (state ^ (state >> 17)) & 4294967295LL;
        state = (state ^ ((state << 5) & 4294967295LL)) & 4294967295LL;
        result += state % 1000003LL;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}