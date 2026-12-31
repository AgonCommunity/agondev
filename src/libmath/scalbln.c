#include <math.h>

float scalblnf(float x, long exp)
{
    /* Clamp before narrowing long to the target's 24-bit int. */
    return ldexpf(x, exp > 300 ? 300 : exp < -300 ? -300 : (int)exp);
}
