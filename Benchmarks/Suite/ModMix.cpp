/* Repeated multiply-modulo, the inner loop of a linear congruential bench. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 500000; i++) result = (result + i * 17) % 1000003;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}