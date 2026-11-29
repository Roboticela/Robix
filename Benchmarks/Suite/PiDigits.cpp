/* Integer series for pi times one million, a pidigits-style kernel. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0, sign = 1;
    for (long long i = 0; i <= 50000; i++) {
        result += sign * (4000000 / (i * 2 + 1));
        sign = -sign;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}