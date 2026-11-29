/* Towers of Hanoi move count. */
#include <stdio.h>
#include <stdlib.h>
static long long moves(long long n) {
    if (n == 0) return 0;
    return moves(n - 1) + 1 + moves(n - 1);
}
static long long run(void) {
    long long result = moves(22);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}