# Single-precision elementary functions

The algorithms come from https://github.com/mirror/newlib-cygwin at
1b7c72fdcc4bde7520407d2d3364146f04fb8312. Each source retains its
upstream filename and notice. The ef_, sf_ and kf_ sources live under
newlib/libm/math except for newlib/libm/common/sf_expm1.c.

This port selects the ANSI C binary32 paths (including the older float-only
algorithms where newer implementations require binary64 intermediates).
The private fdlibm.h supplies word access, classification, exceptions via
SoftFloat arithmetic and kernel declarations. Integer bit operations use
32-bit types and wide literals because Agon int has only 24 bits.
All sources use the standard Agondev ABI with 32-bit `float` and 64-bit
`double`. Use `f` suffixes on floating-point constants and single-precision
math functions to avoid widening intermediate results. The second argument
of `nexttowardf` retains its required `long double` precision.

Error paths return IEEE values without a separate errno layer.
Large trigonometric inputs pull in the two-stage pi/2 reduction kernels.

## Binary64 companion

The libmath64 directory uses the corresponding Newlib binary64 sources at
the same revision. The source notices cover both widths. These files
compile with 64-bit double literals by default, use long double entry
points, and export unsuffixed aliases in libagon.a. The eZ80 port
uses explicit 32-bit words. Its private fdlibm.h assumes little-endian
storage. SoftFloat supplies sqrt, fma, rounding and IEEE remainder.

## Accuracy exceptions

The float entry points erff, erfcf, lgammaf and tgammaf deliberately
use the binary64 implementations before rounding to float. This avoids
the cancellation and sign errors in the previous approximations. Calling
these functions can increase code size and execution time in programs
that otherwise use only binary32. See tests/readme.md for the accuracy
vectors and regression budgets.
