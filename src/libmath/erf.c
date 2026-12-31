#include <math.h>

/* Evaluate in binary64 to limit cancellation, then round once to float. */
float erff(float x)
{
    return (float)erfl(x);
}
