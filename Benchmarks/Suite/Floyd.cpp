/* Floyd-Warshall on 24 vertices. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long dist[24 * 24];
    for (int i = 0; i < 576; i++) {
        int y = i / 24, x = i % 24;
        dist[i] = x == y ? 0 : ((x * 7 + y * 3) % 20) + 1;
    }
    for (int k = 0; k < 24; k++)
        for (int y = 0; y < 24; y++)
            for (int x = 0; x < 24; x++) {
                long long alt = dist[y * 24 + k] + dist[k * 24 + x];
                if (alt < dist[y * 24 + x]) dist[y * 24 + x] = alt;
            }
    long long result = 0;
    for (int i = 0; i < 576; i++) result += dist[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}