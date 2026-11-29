/* Josephus problem for 500 people. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int alive[500];
    for (int i = 0; i < 500; i++) alive[i] = 1;
    int at = 0, left = 500;
    while (left > 1) {
        int step = 0;
        while (step < 2) {
            if (alive[at]) step++;
            if (step < 2) at = (at + 1) % 500;
        }
        alive[at] = 0;
        left--;
        at = (at + 1) % 500;
    }
    long long result = 0;
    for (int i = 0; i < 500; i++) if (alive[i]) result = i + 1;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}