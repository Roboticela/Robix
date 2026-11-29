/* Breadth-first search on a 32 by 32 grid. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int seen[1024];
    int qx[1100], qy[1100];
    for (int i = 0; i < 1024; i++) seen[i] = 0;
    seen[0] = 1;
    qx[0] = 0; qy[0] = 0;
    int head = 0, tail = 1;
    long long result = 0;
    while (head < tail) {
        int x = qx[head], y = qy[head];
        head++;
        result++;
        if (x + 1 < 32 && !seen[y * 32 + x + 1]) {
            seen[y * 32 + x + 1] = 1; qx[tail] = x + 1; qy[tail] = y; tail++;
        }
        if (y + 1 < 32 && !seen[(y + 1) * 32 + x]) {
            seen[(y + 1) * 32 + x] = 1; qx[tail] = x; qy[tail] = y + 1; tail++;
        }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}