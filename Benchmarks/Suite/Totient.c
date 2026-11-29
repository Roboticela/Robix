/* Sum of Euler's totient through 10000. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int phi[1025];
    for (int i = 0; i <= 1024; i++) phi[i] = i;
    for (int i = 2; i <= 1024; i++) if (phi[i] == i)
        for (int m = i; m <= 1024; m += i) phi[m] -= phi[m] / i;
    long long result = 0;
    for (int i = 1; i <= 1024; i++) result += phi[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}