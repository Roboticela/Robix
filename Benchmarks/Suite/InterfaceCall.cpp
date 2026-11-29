/* One-implementation interface calls. */
#include <stdio.h>
#include <stdlib.h>
struct OnlyStep { long long (*step)(long long); };
static long long step_value(long long value) { return value + 1; }
static long long run(void) {
    struct OnlyStep worker;
    worker.step = step_value;
    long long result = 0;
    for (int i = 0; i < 200000; i++) result = worker.step(result);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}