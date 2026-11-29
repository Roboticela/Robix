/* Count words in a repeated sentence. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    const char *text = "the quick brown fox jumps";
    long long result = 0;
    for (int rep = 0; rep < 20000; rep++) {
        int inWord = 0;
        for (int index = 0; text[index]; index++) {
            if (text[index] == ' ') inWord = 0;
            else { if (!inWord) result++; inWord = 1; }
        }
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}