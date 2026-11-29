/* Depth-first count of a complete binary heap stored in a list. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long heap[511];
    for (int i = 0; i < 511; i++) heap[i] = i + 1;
    int stack[600];
    int top = 0;
    stack[top++] = 0;
    long long result = 0;
    while (top) {
        int at = stack[--top];
        result += heap[at];
        int left = at * 2 + 1, right = left + 1;
        if (right < 511) stack[top++] = right;
        if (left < 511) stack[top++] = left;
    }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}