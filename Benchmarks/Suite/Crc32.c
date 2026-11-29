/* CRC-32 of a repeated buffer. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 4294967295LL;
    for (int rep = 0; rep < 200; rep++)
        for (int i = 0; i < 64; i++) {
            result ^= 65 + (i % 26);
            for (int bit = 0; bit < 8; bit++) {
                if (result & 1) result = ((result >> 1) ^ 3988292384LL) & 4294967295LL;
                else result = (result >> 1) & 4294967295LL;
            }
        }
    result = (result ^ 4294967295LL) & 4294967295LL;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}