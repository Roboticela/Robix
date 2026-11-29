/* Population count of the integers through 200000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 200000; i++) {
        long long value = i;
        while (value) { result += value & 1; value >>= 1; }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}