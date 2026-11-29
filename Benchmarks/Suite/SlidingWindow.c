/* Maximum sum of a window of five. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[256];
    for (int i = 0; i < 256; i++) values[i] = (i * 13) % 50;
    long long result = 0;
    for (int i = 0; i <= 251; i++) {
        long long sum = values[i] + values[i + 1] + values[i + 2] + values[i + 3] + values[i + 4];
        if (sum > result) result = sum;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}