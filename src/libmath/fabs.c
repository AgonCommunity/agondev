#include <math.h>

float fabsf(float x)
{
    // A full-width mask is lowered to a recursive fabsf call by eZ80 LLVM.
    volatile unsigned char *bytes = (volatile unsigned char *)&x;
    bytes[sizeof x - 1] &= 0x7f;
    return x;
}
