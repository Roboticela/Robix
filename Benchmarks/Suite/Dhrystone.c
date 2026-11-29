/* Dhrystone-like mix of calls, indexes, and string length. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long table[16];
    for (int i = 0; i < 16; i++) table[i] = i;
    const char *text = "DHRYSTONE";
    int length = 0;
    while (text[length]) length++;
    long long result = 0;
    for (long long i = 1; i <= 100000; i++) {
        table[i % 16] = table[(i + 1) % 16] + length;
        result += table[i % 16];
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}