/* Binary search hits and misses. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[512];
    for (int i = 0; i < 512; i++) values[i] = i * 2;
    long long result = 0;
    for (int key = 0; key <= 1023; key++) {
        int lo = 0, hi = 511, found = 0;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (values[mid] == key) { found = 1; break; }
            else if (values[mid] < key) lo = mid + 1;
            else hi = mid - 1;
        }
        result += found;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}