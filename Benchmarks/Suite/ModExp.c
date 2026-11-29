/* Binary modular exponentiation summed over many bases. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long base = 2; base <= 400; base++) {
        long long exp = 100, cur = base, acc = 1;
        while (exp) {
            if (exp & 1) acc = (acc * cur) % 1000000007LL;
            cur = (cur * cur) % 1000000007LL;
            exp >>= 1;
        }
        result += acc;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}