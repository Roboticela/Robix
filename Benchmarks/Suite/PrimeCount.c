/* Trial-division prime count through 20000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 2; n <= 20000; n++) {
        int prime = 1;
        for (long long d = 2; d * d <= n; d++) if (n % d == 0) { prime = 0; break; }
        result += prime;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}