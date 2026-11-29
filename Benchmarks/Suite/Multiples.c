/* Project Euler 1 scaled, the sum of multiples of 3 or 5. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 100000; i++) if (i % 3 == 0 || i % 5 == 0) result += i;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}