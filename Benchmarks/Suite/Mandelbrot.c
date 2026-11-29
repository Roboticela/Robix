/* Integer fixed-point Mandelbrot escape count from the language shootout. */
#include <stdio.h>
#include <stdlib.h>

static long long run(void) {
    long long result = 0;
    for (long long y = 0; y <= 40; y++)
        for (long long x = 0; x <= 80; x++) {
            long long cr = (x - 50) * 40, ci = (y - 20) * 80, zr = 0, zi = 0, n = 0;
            while (n < 40) {
                long long rr = zr * zr / 1000, ii = zi * zi / 1000;
                if (rr + ii > 4000) break;
                long long next = rr - ii + cr;
                zi = (2 * zr * zi) / 1000 + ci;
                zr = next;
                n++;
            }
            result += n;
        }
    return result;
}
int main(void) {
    printf("%lld\n", run());
    return 0;
}