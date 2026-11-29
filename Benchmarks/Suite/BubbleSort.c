/* Bubble sort, the classic exchange benchmark. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[250];
    for (int i = 0; i < 250; i++) values[i] = 250 - i;
    for (int pass = 0; pass < 249; pass++)
        for (int i = 0; i < 249; i++)
            if (values[i] > values[i + 1]) {
                long long tmp = values[i]; values[i] = values[i + 1]; values[i + 1] = tmp;
            }
    long long result = 0;
    for (int i = 0; i < 250; i++) result += values[i] * (i + 1);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}