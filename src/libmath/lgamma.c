#include <math.h>

/* Evaluate in binary64 to limit cancellation, then round once to float. */
float lgammaf(float x)
{
    return (float)lgammal(x);
}
