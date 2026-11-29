/* Binary-tree allocation checksum from the language shootout. */
#include <stdio.h>
#include <stdlib.h>
struct Tree { long long depth; };
static long long make_tree(long long level) {
    struct Tree *node = (struct Tree *)malloc(sizeof(struct Tree));
    node->depth = level;
    long long result = 1;
    if (level != 0) result = make_tree(level - 1) + make_tree(level - 1) + level;
    free(node);
    return result;
}
static long long run(void) {
    long long result = make_tree(14);
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}