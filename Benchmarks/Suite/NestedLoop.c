/* Dhrystone-style nested counting loop. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long y = 1; y <= 400; y++)
        for (long long x = 1; x <= 400; x++) result += x + y;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}