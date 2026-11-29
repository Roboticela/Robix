/* Rotate a buffer and checksum it. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[256];
    for (int i = 0; i < 256; i++) values[i] = i;
    for (int rep = 0; rep < 500; rep++) {
        long long first = values[0];
        for (int i = 0; i < 255; i++) values[i] = values[i + 1];
        values[255] = first;
    }
    long long result = 0;
    for (int i = 0; i < 256; i++) result += values[i] * (i + 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}