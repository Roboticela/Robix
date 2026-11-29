/* Reverse complement checksum from the language shootout. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    int text[256];
    for (int i = 0; i < 256; i++) text[i] = "ACGT"[i % 4];
    long long result = 0;
    for (int rep = 0; rep < 2000; rep++)
        for (int i = 0; i < 256; i++) {
            int base = text[255 - i], comp = 'T';
            if (base == 'C') comp = 'G';
            if (base == 'G') comp = 'C';
            if (base == 'T') comp = 'A';
            result += comp;
        }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}