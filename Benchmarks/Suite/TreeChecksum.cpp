/* Recursive binary-tree node checksum without a heap. */
#include <stdio.h>
#include <stdlib.h>
static long long walk(long long level) {
    if (level == 0) return 1;
    return walk(level - 1) + walk(level - 1) + level;
}
static long long run(void) {
    long long result = walk(18);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}