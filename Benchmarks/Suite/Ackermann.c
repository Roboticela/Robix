/* Ackermann function, the standard recursion stress test. */
#include <stdio.h>
#include <stdlib.h>
static long long ack(long long m, long long n) {
    if (m == 0) return n + 1;
    if (n == 0) return ack(m - 1, 1);
    return ack(m - 1, ack(m, n - 1));
}
static long long run(void) {
    long long result = 0;
    for (int i = 1; i <= 40; i++) result += ack(3, 6);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}