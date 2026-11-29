/* Horner polynomial evaluation repeated across many inputs. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long n = 1; n <= 200000; n++) {
        long long acc = 0;
        acc = acc * n + 3;
        acc = acc * n + 5;
        acc = acc * n + 7;
        acc = acc * n + 9;
        result += acc % 1000003;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}