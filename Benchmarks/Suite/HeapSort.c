/* Heapsort of a congruential sequence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[260];
    long long state = 1;
    int n = 256;
    for (int i = 1; i <= n; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        values[i] = state % 100000;
        int hole = i;
        long long key = values[hole];
        while (hole > 1 && values[hole / 2] < key) { values[hole] = values[hole / 2]; hole /= 2; }
        values[hole] = key;
    }
    long long result = 0;
    for (int taken = 1; taken <= n; taken++) {
        result += values[1] * taken;
        long long last = values[n - taken + 1];
        int hole = 1, go = 1;
        while (go) {
            int child = hole * 2;
            if (child > n - taken) go = 0;
            else {
                if (child + 1 <= n - taken && values[child + 1] > values[child]) child++;
                if (values[child] > last) { values[hole] = values[child]; hole = child; }
                else go = 0;
            }
        }
        values[hole] = last;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}