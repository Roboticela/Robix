/* Dot product of two sequences. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 200000; i++) result += (i % 100) * ((i * 3) % 100);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}