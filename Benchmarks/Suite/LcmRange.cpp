/* Least common multiple of the integers from 1 through 20. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 1;
    for (long long n = 1; n <= 20; n++) {
        long long a = result, b = n;
        while (b) { long long next = a % b; a = b; b = next; }
        result = result / a * n;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}