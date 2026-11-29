/* Mutual recursion of the odd and even predicates. */
#include <stdio.h>
#include <stdlib.h>
static long long is_odd(long long n);
static long long is_even(long long n) {
    if (n == 0) return 1;
    return is_odd(n - 1);
}
static long long is_odd(long long n) {
    if (n == 0) return 0;
    return is_even(n - 1);
}
static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 5000; i++) result += is_even(i);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}