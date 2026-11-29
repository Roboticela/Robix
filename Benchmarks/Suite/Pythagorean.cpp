/* Project Euler 9, the special Pythagorean triplet product. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long a = 1; a <= 998; a++)
        for (long long b = a + 1; b <= 998; b++) {
            long long c = 1000 - a - b;
            if (b < c && a * a + b * b == c * c) result = a * b * c;
        }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}