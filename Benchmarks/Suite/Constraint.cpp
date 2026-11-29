/* Constraint propagation of three variables. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long a = 1, b = 2, c = 3;
    for (int i = 0; i < 200000; i++) { a = b + 1; b = c + a; c = a + 2; }
    long long result = a + b + c;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}