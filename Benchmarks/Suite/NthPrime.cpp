/* The 2000th prime. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long seen = 0, n = 1, result = 0;
    while (seen < 2000) {
        n++;
        int prime = 1;
        for (long long d = 2; d * d <= n; d++) if (n % d == 0) { prime = 0; break; }
        seen += prime;
    }
    result = n;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}