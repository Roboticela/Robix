/* Euclid's algorithm over a square of inputs. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long a = 1; a <= 300; a++) {
        for (long long b = 1; b <= 300; b++) {
            long long x = a, y = b;
            while (y) { long long next = x % y; x = y; y = next; }
            result += x;
        }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}