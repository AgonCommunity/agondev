#include <math.h>

float hypotf(float x, float y)
{
    if (isinf(x) || isinf(y)) return INFINITY;
    if (isnan(x) || isnan(y)) return x + y;
    x = fabsf(x);
    y = fabsf(y);
    if (x < y) {
        float t = x;
        x = y;
        y = t;
    }
    if (y == 0) return x;
    /* Scale both operands by the same power of two before squaring. */
    int e;
    float a = frexpf(x, &e);
    /* Below this ratio the correction is less than half an ulp. */
    if (ilogbf(y) < e - 14) return x;
    float b = ldexpf(y, -e);
    return ldexpf(sqrtf(a*a + b*b), e);
}
