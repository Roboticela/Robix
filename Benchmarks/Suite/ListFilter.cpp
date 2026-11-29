/* Sum of the even values in a list. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[512];
    for (int i = 0; i < 512; i++) values[i] = i + 1;
    long long result = 0;
    for (int i = 0; i < 512; i++) if ((values[i] & 1) == 0) result += values[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}