/* Count of happy numbers below 20000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 20000; n++) {
        long long value = n, guard = 0;
        while (value != 1 && guard < 32) {
            long long next = 0;
            while (value) { long long digit = value % 10; next += digit * digit; value /= 10; }
            value = next;
            guard++;
        }
        if (value == 1) result++;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}