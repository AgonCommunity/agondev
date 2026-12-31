#include <math.h>

/* Evaluate in binary64 to limit cancellation, then round once to float. */
float erfcf(float x)
{
    return (float)erfcl(x);
}
