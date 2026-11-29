/* Project Euler 30, sum of numbers equal to the fifth powers of their digits. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 2; n <= 200000; n++) {
        long long value = n, sum = 0;
        while (value) {
            long long digit = value % 10;
            sum += digit * digit * digit * digit * digit;
            value /= 10;
        }
        if (sum == n) result += n;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}