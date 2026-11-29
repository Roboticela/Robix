/* Iterative quicksort of a congruential sequence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[256];
    long long state = 1;
    for (int i = 0; i < 256; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        values[i] = state % 100000;
    }
    int lows[300], highs[300], top = 0;
    lows[top] = 0; highs[top] = 255; top++;
    while (top) {
        top--;
        int lo = lows[top], hi = highs[top];
        if (lo < hi) {
            long long pivot = values[hi];
            int store = lo;
            for (int i = lo; i < hi; i++) if (values[i] <= pivot) {
                long long tmp = values[store]; values[store] = values[i]; values[i] = tmp; store++;
            }
            long long tmp = values[store]; values[store] = values[hi]; values[hi] = tmp;
            lows[top] = lo; highs[top] = store - 1; top++;
            lows[top] = store + 1; highs[top] = hi; top++;
        }
    }
    long long result = 0;
    for (int i = 0; i < 256; i++) result += values[i] * (i + 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}