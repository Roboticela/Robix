/* Sum of cubes, an integer Whetstone kernel. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 5000; i++) result += i * i * i;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}