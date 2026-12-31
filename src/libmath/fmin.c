#include <math.h>

float fminf(float x, float y)
{
    if (isnan(x)) return y;
    if (isnan(y)) return x;
    if (x == 0 && y == 0) return signbit(x) ? x : y;
    return x < y ? x : y;
}
