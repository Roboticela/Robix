/* Integer saxpy, the BLAS vector update. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 200000; i++) result += 3 * (i % 50) + (i % 7);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}