/* 16 by 16 integer matrix product, repeated. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long a[256], b[256], c[256];
    for (int i = 0; i < 256; i++) { a[i] = (i * 3 + 1) % 97; b[i] = (i * 5 + 2) % 97; }
    for (int rep = 0; rep < 30; rep++) {
        for (int i = 0; i < 256; i++) c[i] = 0;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                long long sum = 0;
                for (int k = 0; k < 16; k++) sum += a[y * 16 + k] * b[k * 16 + x];
                c[y * 16 + x] = sum;
            }
        for (int i = 0; i < 256; i++) a[i] = c[i] % 97;
    }
    long long result = 0;
    for (int i = 0; i < 256; i++) result += c[i];
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}