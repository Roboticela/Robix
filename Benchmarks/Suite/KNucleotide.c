/* Count of one codon in a generated sequence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int text[1024];
    long long state = 1;
    for (int i = 0; i < 1024; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        text[i] = (int)(state % 4);
    }
    long long result = 0;
    for (int i = 0; i < 1022; i++) if (text[i] == 2 && text[i + 1] == 2 && text[i + 2] == 3) result++;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}