/* Lattice paths across a 16 by 16 grid. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long row[17];
    for (int i = 0; i <= 16; i++) row[i] = 1;
    for (int y = 1; y <= 16; y++)
        for (int x = 1; x <= 16; x++) row[x] += row[x - 1];
    long long result = row[16];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}