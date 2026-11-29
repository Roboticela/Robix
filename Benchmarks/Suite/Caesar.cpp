/* Caesar-cipher checksum of a repeated alphabet. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (int rep = 0; rep < 20000; rep++)
        for (int i = 0; i < 26; i++) result += ((65 + i + 3 - 65) % 26) + 65;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}