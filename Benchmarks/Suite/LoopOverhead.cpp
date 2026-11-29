/* Empty counted loop, the loop-overhead microbenchmark. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long i = 1; i <= 5000000; i++) result += 1;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}