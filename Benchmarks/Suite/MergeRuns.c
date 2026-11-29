/* Merge of two sorted runs. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long leftv[256], rightv[256];
    for (int i = 0; i < 256; i++) { leftv[i] = i * 2; rightv[i] = i * 2 + 1; }
    int i = 0, j = 0, rank = 1;
    long long result = 0;
    while (i < 256 && j < 256) {
        if (leftv[i] <= rightv[j]) result += leftv[i++] * rank;
        else result += rightv[j++] * rank;
        rank++;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}