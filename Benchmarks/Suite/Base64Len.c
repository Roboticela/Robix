/* Encoded length of buffers from 1 to 100000 bytes. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 100000; n++) result += ((n + 2) / 3) * 4;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}