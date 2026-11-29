/* Sum of integer quotients, the divisor loop from number-theory benches. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 200000; i++) result += 200000 / i;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}