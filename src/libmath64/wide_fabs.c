#include "fdlibm.h"

long double fabsl(long double x)
{
    // A full-width mask is lowered to a recursive fabsl call by eZ80 LLVM.
    // Clear the sign byte in place on this little-endian binary64 target.
    volatile unsigned char *bytes = (volatile unsigned char *)&x;
    bytes[sizeof x - 1] &= 0x7f;
    return x;
}

double fabs(double) __attribute__((alias("fabsl")));
