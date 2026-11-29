/* Sum of proper divisors through 4000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 4000; n++) {
        long long sum = 0;
        for (long long d = 1; d < n; d++) if (n % d == 0) sum += d;
        result += sum;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}