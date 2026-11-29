/* Recursive Fibonacci, the classic call benchmark. */
#include <stdio.h>
#include <stdlib.h>
static long long fib(long long n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}
static long long run(void) {
    long long result = fib(32);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}