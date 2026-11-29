/* Index-linked list walk. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long value[512], next[512];
    for (int i = 0; i < 512; i++) { value[i] = i + 1; next[i] = i == 511 ? -1 : i + 1; }
    long long result = 0;
    for (int at = 0; at != -1; at = (int)next[at]) result += value[at];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}