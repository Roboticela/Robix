/* Digit sum of 2 to the 1000, Project Euler 16. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int digits[400];
    int len = 1;
    digits[0] = 1;
    for (int step = 0; step < 1000; step++) {
        int carry = 0;
        for (int i = 0; i < len; i++) {
            int value = digits[i] * 2 + carry;
            digits[i] = value % 10;
            carry = value / 10;
        }
        if (carry) digits[len++] = carry;
    }
    long long result = 0;
    for (int i = 0; i < len; i++) result += digits[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}