/* Levenshtein distance of two short strings, repeated. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (int rep = 1; rep <= 200; rep++) {
        long long prev[13], cur[13];
        for (int j = 0; j <= 12; j++) prev[j] = j;
        for (int i = 1; i <= 12; i++) {
            cur[0] = i;
            for (int j = 1; j <= 12; j++) {
                int cost = ((i * 3 + rep) % 7 == (j * 5) % 7) ? 0 : 1;
                long long del = prev[j] + 1, ins = cur[j - 1] + 1, sub = prev[j - 1] + cost;
                long long best = del;
                if (ins < best) best = ins;
                if (sub < best) best = sub;
                cur[j] = best;
            }
            for (int j = 0; j <= 12; j++) prev[j] = cur[j];
        }
        result += prev[12];
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}