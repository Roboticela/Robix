/* Recursive range sum. */
#include <stdio.h>
#include <stdlib.h>
static long long slice(long long lo, long long hi) {
    if (lo == hi) return lo;
    long long mid = (lo + hi) / 2;
    return slice(lo, mid) + slice(mid + 1, hi);
}
static long long run(void) {
    long long result = slice(1, 20000);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}