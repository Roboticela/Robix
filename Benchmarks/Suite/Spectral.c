/* One power iteration of a small spectral-norm matrix. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long u[32], v[32];
    for (int i = 0; i < 32; i++) u[i] = 1;
    for (int rep = 0; rep < 40; rep++) {
        for (int i = 0; i < 32; i++) {
            long long sum = 0;
            for (int j = 0; j < 32; j++) sum += u[j] / (i + j + 1);
            v[i] = sum;
        }
        for (int i = 0; i < 32; i++) u[i] = v[i];
    }
    long long result = 0;
    for (int i = 0; i < 32; i++) result += u[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}