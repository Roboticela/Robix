/* Fannkuch pancake flips from the Computer Language Benchmarks Game. */
#include <stdio.h>
#include <stdlib.h>
static int flips(int n) {
    int perm1[12], perm[12], count[12];
    for (int i = 0; i < n; i++) perm1[i] = i;
    int r = n, maxFlips = 0;
    for (;;) {
        while (r != 1) { count[r - 1] = r; r--; }
        for (int i = 0; i < n; i++) perm[i] = perm1[i];
        int nflips = 0, perm0 = perm[0];
        while (perm0) {
            for (int lo = 0, hi = perm0; lo < hi; lo++, hi--) {
                int tmp = perm[lo]; perm[lo] = perm[hi]; perm[hi] = tmp;
            }
            nflips++;
            perm0 = perm[0];
        }
        if (nflips > maxFlips) maxFlips = nflips;
        for (;;) {
            if (r == n) return maxFlips;
            int p0 = perm1[0];
            for (int i = 0; i < r; i++) perm1[i] = perm1[i + 1];
            perm1[r] = p0;
            if (--count[r] > 0) break;
            r++;
        }
    }
}
static long long run(void) {
    long long result = flips(8);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}