/* Integer square roots, the Babylonian kernel summed once per input. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 100000; n++) {
        long long guess = n;
        guess = (guess + n / guess) / 2;
        guess = (guess + n / guess) / 2;
        guess = (guess + n / guess) / 2;
        result += guess;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}