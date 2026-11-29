/* Linear search over a packed table. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long values[256];
    for (int i = 0; i < 256; i++) values[i] = i * 3;
    long long result = 0;
    for (int key = 0; key <= 767; key++) {
        int found = 0;
        for (int i = 0; i < 256; i++) if (values[i] == key) found = 1;
        result += found;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}