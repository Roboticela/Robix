/* N-queens counted with bit masks, the standard backtracking bench. */
#include <stdio.h>
#include <stdlib.h>
static long long solve(int all, int ld, int rd, int col) {
    if (col == all) return 1;
    long long count = 0;
    int bits = all & ~(ld | rd | col);
    while (bits) {
        int bit = bits & -bits;
        bits -= bit;
        count += solve(all, (ld | bit) << 1, (rd | bit) >> 1, col | bit);
    }
    return count;
}
static long long run(void) {
    long long result = solve(4095, 0, 0, 0);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}