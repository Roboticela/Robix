/* 0-1 knapsack dynamic program. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long best[201];
    for (int w = 0; w <= 200; w++) best[w] = 0;
    for (int item = 0; item < 20; item++) {
        int weight = item + 1;
        long long value = (item * 5 + 3) % 30;
        for (int w = 200; w >= weight; w--) {
            long long take = best[w - weight] + value;
            if (take > best[w]) best[w] = take;
        }
    }
    long long result = best[200];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}