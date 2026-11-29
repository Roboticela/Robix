/* Sum of binary-reflected Gray codes. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 0; i <= 200000; i++) result += i ^ (i >> 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}