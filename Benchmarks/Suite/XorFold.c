/* Xor of the integers through 1000000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 1000000; i++) result ^= i;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}