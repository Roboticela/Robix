/* Scan a source text for braces, the front-end microbenchmark. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    const char *text = "function Main() -> Int { Return 0; }";
    long long result = 0;
    int length = 0;
    while (text[length]) length++;
    for (int rep = 0; rep < 20000; rep++)
        for (int index = 0; index < length; index++)
            if (text[index] == '{' || text[index] == '}') result++;
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}