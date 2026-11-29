/* FASTA base selection from the language shootout, as an integer checksum. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0, state = 42;
    for (int i = 0; i < 100000; i++) {
        state = (state * 3877 + 29573) % 139968;
        long long pick = state % 100, base = 65;
        if (pick >= 30) base = 67;
        if (pick >= 50) base = 71;
        if (pick >= 80) base = 84;
        result += base;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}