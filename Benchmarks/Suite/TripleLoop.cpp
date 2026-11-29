/* Three-deep loop used by numeric kernels. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long z = 1; z <= 40; z++)
        for (long long y = 1; y <= 40; y++)
            for (long long x = 1; x <= 40; x++) result += x * y + z;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}