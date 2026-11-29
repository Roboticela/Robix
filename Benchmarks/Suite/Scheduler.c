/* Round-robin scheduler checksum. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long leftv[4] = {1000, 2000, 3000, 4000};
    long long result = 0;
    int id = 0, live = 4;
    while (live) {
        if (leftv[id]) {
            leftv[id]--;
            result += id + 1;
            if (!leftv[id]) live--;
        }
        id = (id + 1) % 4;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}