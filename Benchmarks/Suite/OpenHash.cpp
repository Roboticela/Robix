/* Open-addressed hash inserts and lookups. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long slots[256];
    for (int i = 0; i < 256; i++) slots[i] = -1;
    for (int key = 1; key <= 180; key++) {
        int slot = (key * 17) % 256;
        while (slots[slot] != -1) slot = (slot + 1) % 256;
        slots[slot] = key;
    }
    long long result = 0;
    for (int key = 1; key <= 180; key++) {
        int slot = (key * 17) % 256;
        while (slots[slot] != key) slot = (slot + 1) % 256;
        result++;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}