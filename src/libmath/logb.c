#include <math.h>

float logbf(float x)
{
    if (x == 0) return -1.0f / fabsf(x);
    if (!isfinite(x)) return x*x;
    return (float)ilogbf(x);
}
