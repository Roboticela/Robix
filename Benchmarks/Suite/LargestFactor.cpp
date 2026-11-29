/* Largest prime factor sweep, the Project Euler 3 kernel. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n0 = 2; n0 <= 3000; n0++) {
        long long n = n0, factor = 2, last = 1;
        while (factor * factor <= n) {
            if (n % factor == 0) { last = factor; n /= factor; }
            else factor++;
        }
        if (n > last) last = n;
        result += last;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}