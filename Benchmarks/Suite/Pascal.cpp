/* Middle binomial coefficient, the Pascal-row benchmark. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long row[40];
    row[0] = 1;
    int len = 1;
    for (int n = 1; n <= 32; n++) {
        long long next[40];
        next[0] = 1;
        for (int i = 0; i < n - 1; i++) next[i + 1] = row[i] + row[i + 1];
        next[n] = 1;
        len = n + 1;
        for (int i = 0; i < len; i++) row[i] = next[i];
    }
    long long result = row[16];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}