/* Direct method calls, the object-call microbenchmark. */
#include <stdio.h>
#include <stdlib.h>
struct Counter { long long (*next)(long long); };
static long long next_value(long long value) { return value + 1; }
static long long run(void) {
    struct Counter counter;
    counter.next = next_value;
    long long result = 0;
    for (int i = 0; i < 200000; i++) result = counter.next(result);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}