/* Project Euler 6, the square of the sum minus the sum of squares. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long sum = 0, squares = 0;
    for (long long i = 1; i <= 10000; i++) { sum += i; squares += i * i; }
    long long result = sum * sum - squares;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}