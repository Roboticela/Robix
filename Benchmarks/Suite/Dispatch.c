/* Calls spread across four small functions. */
#include <stdio.h>
#include <stdlib.h>
static long long fa(long long n) { return n + 1; }
static long long fb(long long n) { return n + 2; }
static long long fc(long long n) { return n + 3; }
static long long fd(long long n) { return n + 4; }
static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 100000; i++) {
        if ((i & 3) == 0) result += fa(i);
        if ((i & 3) == 1) result += fb(i);
        if ((i & 3) == 2) result += fc(i);
        if ((i & 3) == 3) result += fd(i);
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}