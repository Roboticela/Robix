/* Count of pairs that add to a target. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[200];
    for (int i = 0; i < 200; i++) values[i] = (i * 17) % 80;
    long long result = 0;
    for (int i = 0; i < 200; i++)
        for (int j = i + 1; j < 200; j++)
            if (values[i] + values[j] == 40) result++;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}