/* Longest common subsequence length. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long dp[13 * 13];
    for (int i = 0; i < 13 * 13; i++) dp[i] = 0;
    for (int i = 1; i <= 12; i++)
        for (int j = 1; j <= 12; j++) {
            if ((i * 3) % 5 == (j * 2) % 5) dp[i * 13 + j] = dp[(i - 1) * 13 + (j - 1)] + 1;
            else {
                long long up = dp[(i - 1) * 13 + j], left = dp[i * 13 + (j - 1)];
                dp[i * 13 + j] = up > left ? up : left;
            }
        }
    long long result = dp[12 * 13 + 12];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}