/* Manhattan length of a congruential walk. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long state = 7, x = 0, y = 0;
    for (int i = 0; i < 200000; i++) {
        state = (state * 1103515245LL + 12345) & 2147483647LL;
        if ((state & 3) == 0) x++;
        if ((state & 3) == 1) x--;
        if ((state & 3) == 2) y++;
        if ((state & 3) == 3) y--;
    }
    if (x < 0) x = -x;
    if (y < 0) y = -y;
    long long result = x + y;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}