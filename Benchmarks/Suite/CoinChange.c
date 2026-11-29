/* Coin-change combination count. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long ways[201];
    for (int i = 0; i <= 200; i++) ways[i] = 0;
    ways[0] = 1;
    for (int coin = 1; coin <= 8; coin++) {
        int value = coin * coin;
        for (int amount = value; amount <= 200; amount++) ways[amount] += ways[amount - value];
    }
    long long result = ways[200];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}