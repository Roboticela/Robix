/* Takeuchi function from the Gabriel benchmarks. */
#include <stdio.h>
#include <stdlib.h>
static long long tak(long long x, long long y, long long z) {
    if (y >= x) return z;
    return tak(tak(x - 1, y, z), tak(y - 1, z, x), tak(z - 1, x, y));
}
static long long run(void) {
    long long result = tak(12, 8, 4);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}