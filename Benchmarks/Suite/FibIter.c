/* Iterative Fibonacci, the standard integer recurrence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long a = 0, b = 1, result = 0;
    for (int i = 1; i <= 70; i++) { long long next = a + b; a = b; b = next; }
    result = a;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}