/* Sum of digit reversals. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 100000; n++) {
        long long value = n, rev = 0;
        while (value) { rev = rev * 10 + value % 10; value /= 10; }
        result += rev;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}