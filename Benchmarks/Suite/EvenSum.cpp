/* Branchy sum of the even integers. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 1000000; i++) if ((i & 1) == 0) result += i;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}