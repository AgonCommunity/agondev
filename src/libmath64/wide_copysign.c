#include "fdlibm.h"

long double copysignl(long double x, long double y)
{
    /* Clang 22 lowers the full-width mask idiom back to copysignl. */
    volatile unsigned char *a = (unsigned char *)&x;
    const unsigned char *b = (const unsigned char *)&y;
    a[sizeof x - 1] = (a[sizeof x - 1] & 0x7f) | (b[sizeof y - 1] & 0x80);
    return x;
}

double copysign(double, double) __attribute__((alias("copysignl")));
