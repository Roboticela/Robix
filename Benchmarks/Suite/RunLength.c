/* Run-length encoding length of a patterned buffer. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (int rep = 0; rep < 2000; rep++) {
        int prev = -1;
        for (int i = 0; i < 64; i++) {
            int value = (i / 4) % 7;
            if (value != prev) { result++; prev = value; }
        }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}