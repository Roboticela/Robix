/* Integer n-body energy after a short kick, from the language shootout. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long px[5], py[5], vx[5], vy[5];
    for (int i = 0; i < 5; i++) { px[i] = i * 30 - 60; py[i] = i * 17 - 40; vx[i] = 0; vy[i] = 0; }
    for (int step = 0; step < 200; step++) {
        for (int i = 0; i < 5; i++)
            for (int j = i + 1; j < 5; j++) {
                long long dx = px[i] - px[j], dy = py[i] - py[j];
                vx[i] -= dx / 50; vy[i] -= dy / 50;
                vx[j] += dx / 50; vy[j] += dy / 50;
            }
        for (int i = 0; i < 5; i++) { px[i] += vx[i]; py[i] += vy[i]; }
    }
    long long result = 0;
    for (int i = 0; i < 5; i++) result += px[i] * px[i] + py[i] * py[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}