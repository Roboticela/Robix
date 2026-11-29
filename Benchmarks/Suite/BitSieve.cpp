/* Bit-packed sieve of Eratosthenes through 30000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long bits[1024];
    for (int i = 0; i < 1024; i++) bits[i] = 0;
    for (int n = 2; n <= 29999; n++) {
        if ((bits[n >> 5] & (1LL << (n & 31))) == 0) {
            for (int m = n + n; m <= 29999; m += n) bits[m >> 5] |= 1LL << (m & 31);
        }
    }
    long long result = 0;
    for (int n = 2; n <= 29999; n++) if ((bits[n >> 5] & (1LL << (n & 31))) == 0) result++;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}