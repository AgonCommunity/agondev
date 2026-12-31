#include <errno.h>
#include <fenv.h>
#include <math.h>

float tgammaf(float x)
{
    if (x == 0) {
        errno = ERANGE;
        return 1.0f / x;
    }
    if (x < 0 && x == truncf(x)) {
        errno = EDOM;
        feraiseexcept(FE_INVALID);
        return NAN;
    }
    return (float)tgammal(x);
}
