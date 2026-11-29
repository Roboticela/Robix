/* Prefix sums of a fixed sequence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[512];
    for (int i = 0; i < 512; i++) values[i] = i * 3 + 1;
    for (int i = 1; i < 512; i++) values[i] += values[i - 1];
    long long result = values[511];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}