/* Hot field reads, the struct-field microbenchmark. */
#include <stdio.h>
#include <stdlib.h>
struct Sample { long long hot; long long also; };
static long long read_sample(struct Sample row) { return row.hot + row.also; }
static long long run(void) {
    long long result = 0;
    for (int i = 0; i < 100000; i++) {
        struct Sample row;
        row.hot = 1;
        row.also = 2;
        result += read_sample(row);
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}