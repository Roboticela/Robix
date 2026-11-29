/* Insertion sort of a congruential sequence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[400];
    long long state = 1;
    for (int i = 0; i < 400; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        values[i] = state % 100000;
    }
    for (int i = 1; i < 400; i++) {
        long long key = values[i];
        int j = i - 1;
        while (j >= 0 && values[j] > key) { values[j + 1] = values[j]; j--; }
        values[j + 1] = key;
    }
    long long result = 0;
    for (int i = 0; i < 400; i++) result += values[i] * (i + 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}