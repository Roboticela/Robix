/* Allocate and drop a one-element list on every iteration. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (int i = 1; i <= 2000; i++) {
        long long *values = (long long *)malloc(2 * sizeof(long long));
        values[0] = 1;
        values[1] = i;
        result += values[0];
        free(values);
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}