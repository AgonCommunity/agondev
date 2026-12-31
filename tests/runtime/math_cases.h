/* Included once for each public math ABI. T, U, FN, REF and MIN_EXP2
 * select the floating type, raw bits, symbol, reference and least power. */
static void FN(accuracy)(T got, T expected, unsigned limit, const char *name) {
    union { T value; U bits; } a = {got}, b = {expected}, inf = {INFINITY};
    U sign = (U)1 << (8 * sizeof(T) - 1);
    U delta = a.bits > b.bits ? a.bits - b.bits : b.bits - a.bits;
    // For same-sign finite numbers the encoding distance is the ULP count.
    int ok = a.bits == b.bits ||
        (!((a.bits ^ b.bits) & sign) && (a.bits & ~sign) < inf.bits &&
         (b.bits & ~sign) < inf.bits && delta <= limit);
    check(ok, __LINE__, name);
    if (!ok && failures <= 20) {
        char hex[40], *p = hex;
        for (int i = sizeof(T)-1; i >= 0; --i)
            p += sprintf(p, "%02X", (unsigned)((b.bits >> (8*i)) & 255));
        *p++ = '/';
        for (int i = sizeof(T)-1; i >= 0; --i)
            p += sprintf(p, "%02X", (unsigned)((a.bits >> (8*i)) & 255));
        printf("expected/got %s (%u ULP)\n", hex, limit);
        if (report) fprintf(report, "expected/got %s (%u ULP)\n", hex, limit);
    }
}

#define EXACT(expr, want) FN(accuracy)((expr), (want), 0, #expr)
static void FN(math_tests)(void) {
    _Static_assert(sizeof(T) == sizeof(U), "unexpected math ABI");
    int saved_errno = errno;
    fenv_t saved;
    fegetenv(&saved);
    fesetenv(FE_DFL_ENV);
    static const struct math_vector {
        T (*unary)(T);
        T (*binary)(T, T);
        T x, y, expected;
        unsigned limit;
        const char *name;
    } vectors[] = {
#define REF1(fn,x,f,d,k) {FN(fn), NULL, x, 0, REF(f,d), k, #fn "(" #x ")"},
#define REF2(fn,x,y,f,d,k) {NULL, FN(fn), x, y, REF(f,d), k, #fn "(" #x "," #y ")"},
#include "math_vectors.h"
#undef REF1
#undef REF2
    };
    for (sample = 0; sample < (int)(sizeof vectors / sizeof vectors[0]); ++sample) {
        const struct math_vector *v = vectors + sample;
        T got = v->unary ? v->unary(v->x) : v->binary(v->x, v->y);
        FN(accuracy)(got, v->expected, v->limit, v->name);
    }

    sample = -1;
    const T nz = -0.0, inf = INFINITY, q = NAN;
    union { U bits; T value; } least = {1}, normal = {(U)1 << FRACTION};
    const T tiny = least.value;
    CHECK(isnan(FN(nan)("")));
    CHECK(isnan(q) && !isfinite(q) && !isnormal(q) && !isinf(q));
    CHECK(isinf(-inf) && !isnan(inf) && !isfinite(inf) && !isnormal(inf));
    CHECK(isfinite(nz) && !isnormal(nz) && signbit(nz) && !signbit((T)0));
    CHECK(isfinite(tiny) && !isnormal(tiny) && isnormal(normal.value));
    feclearexcept(FE_ALL_EXCEPT);
    CHECK(isnan(FN(sqrt)(-1)));
    CHECK(fetestexcept(FE_INVALID));
    CHECK(isnan(FN(fdim)(q, 2)));
    CHECK(isnan(FN(fdim)(2, q)));
    CHECK(isnan(FN(fmin)(q, q)));
    CHECK(isnan(FN(fmax)(q, q)));
    CHECK(isnan(FN(hypot)(1, q)));
    feclearexcept(FE_ALL_EXCEPT);
    CHECK(isnan(FN(tgamma)(-2)));
    CHECK(fetestexcept(FE_INVALID));
    CHECK(isnan(FN(tgamma)(-inf)));
    feclearexcept(FE_ALL_EXCEPT);
    EXACT(FN(tgamma)(nz), -inf);
    CHECK(fetestexcept(FE_DIVBYZERO));
    EXACT(FN(tgamma)(0), inf);
    EXACT(FN(lgamma)(-2), inf);
    EXACT(FN(erf)(nz), nz);
    EXACT(FN(erf)(-inf), -1);
    EXACT(FN(erfc)(-inf), 2);
    EXACT(FN(erfc)(inf), 0);
    EXACT(FN(copysign)(-tiny, 1), tiny);
    EXACT(FN(copysign)(inf, -1), -inf);
    EXACT(FN(logb)(-8), 3);
    EXACT(FN(logb)(-tiny), MIN_EXP2);
    EXACT(FN(fdim)(inf, inf), 0);
    EXACT(FN(fmax)(0, nz), 0);
    EXACT(FN(fmin)(nz, 0), nz);
    EXACT(FN(logb)(-inf), inf);
    EXACT(FN(logb)(nz), -inf);
    CHECK(isnan(FN(log)(-1)));
    CHECK(isnan(FN(sin)(inf)));
    CHECK(isnan(FN(pow)(-2, 0.5)));
    CHECK(isnan(FN(fmod)(1, 0)));
    CHECK(isnan(FN(fma)(inf, 0, 1)));
    CHECK(isnan(FN(exp)(q)));
    EXACT(FN(fmin)(q, 2), 2);
    EXACT(FN(fmax)(q, 2), 2);
    EXACT(FN(fmin)(2, q), 2);
    EXACT(FN(fmax)(2, q), 2);
    EXACT(FN(fmin)(0, nz), nz);
    EXACT(FN(fmax)(nz, 0), 0);
    EXACT(FN(hypot)(inf, q), inf);
    EXACT(FN(hypot)(q, -inf), inf);
    EXACT(FN(hypot)(3*tiny, 4*tiny), 5*tiny);
    T large = REF(0x1p120f, 0x1p1000);
    EXACT(FN(hypot)(3*large, 4*large), 5*large);
    EXACT(FN(hypot)(-large, tiny), large);
    feclearexcept(FE_ALL_EXCEPT);
    EXACT(FN(scalbln)(-1, LONG_MAX), -inf);
    CHECK(fetestexcept(FE_OVERFLOW));
    EXACT(FN(scalbln)(1, LONG_MIN), 0);
    CHECK(fetestexcept(FE_UNDERFLOW));
    EXACT(FN(scalbln)(nz, LONG_MAX), nz);
    EXACT(FN(scalbln)(-inf, LONG_MIN), -inf);
    EXACT(FN(log)(nz), -inf);
    EXACT(FN(exp)(-inf), 0);
    EXACT(FN(exp)(inf), inf);
    EXACT(FN(sqrt)(inf), inf);
    EXACT(FN(pow)(q, 0), 1);
    EXACT(FN(copysign)(1, nz), -1);
    EXACT(FN(fabs)(nz), 0);
    EXACT(FN(sqrt)(nz), nz);
    EXACT(FN(sin)(nz), nz);
    EXACT(FN(atan2)(nz, 1), nz);
    EXACT(FN(expm1)(nz), nz);
    EXACT(FN(log1p)(nz), nz);
    EXACT(FN(fmod)(-6, 3), nz);
    EXACT(FN(fdim)(1, 2), 0);
    EXACT(FN(fdim)(5, 2), 3);
    EXACT(FN(remainder)(7, 2), -1);
    int quo = 0;
    EXACT(FN(remquo)(-7, 2, &quo), 1);
    CHECK(quo == -4);
    T whole = 0;
    EXACT(FN(modf)(-2.75, &whole), -0.75);
    EXACT(whole, -2);
    // Fused product retains the residual lost by two rounded operations.
    const T eps = REF(0x1p-23f, 0x1p-52);
    EXACT(FN(fma)(1+eps, 1-eps, -1), REF(-0x1p-46f, -0x1p-104));
    EXACT(FN(nextafter)(0, 1), tiny);
    EXACT(FN(nextafter)(-tiny, 0), nz);
    EXACT(FN(nextafter)(nz, 0), 0);
    EXACT(FN(nexttoward)(0, -1), -tiny);
    union { U bits; T value; } largest_sub = {normal.bits - 1};
    EXACT(FN(nextafter)(normal.value, 0), largest_sub.value);
    EXACT(FN(nextafter)(largest_sub.value, inf), normal.value);
    CHECK(!isnormal(largest_sub.value) && isfinite(largest_sub.value));
    CHECK(FN(ilogb)(largest_sub.value) == MIN_EXP2 + FRACTION - 1);
    EXACT(FN(logb)(largest_sub.value), MIN_EXP2 + FRACTION - 1);
    EXACT(FN(nexttoward)(1, 1.0L + 0x1p-52L), 1 + eps);
    EXACT(FN(ldexp)(1, MIN_EXP2), tiny);
    EXACT(FN(scalbn)(tiny, -MIN_EXP2), 1);
    EXACT(FN(scalbln)(-1, MIN_EXP2-1), nz);
    EXACT(FN(logb)(tiny), MIN_EXP2);
    CHECK(FN(ilogb)(tiny) == MIN_EXP2);
    CHECK(FN(ilogb)(0) == FP_ILOGB0);
    int exponent = 0;
    EXACT(FN(frexp)(tiny, &exponent), 0.5);
    CHECK(exponent == MIN_EXP2+1);
    EXACT(FN(sin)(tiny), tiny);
    EXACT(FN(expm1)(-tiny), -tiny);

    static const struct { int mode, pos, neg; } modes[] = {
        {FE_TONEAREST, 2, -2}, {FE_TOWARDZERO, 2, -2},
        {FE_UPWARD, 3, -2}, {FE_DOWNWARD, 2, -3}
    };
    for (sample = 0; sample < 4; ++sample) {
        int mode = modes[sample].mode;
        CHECK(fesetround(mode) == 0 && fegetround() == mode);
        for (int negative = 0; negative < 2; ++negative) {
            T x = negative ? -2.5 : 2.5;
            int want = negative ? modes[sample].neg : modes[sample].pos;
            int away = negative ? -3 : 3;
            feclearexcept(FE_ALL_EXCEPT);
            EXACT(FN(nearbyint)(x), want);
            CHECK(!fetestexcept(FE_INEXACT));
            EXACT(FN(rint)(x), want);
            CHECK(fetestexcept(FE_INEXACT));
            CHECK(FN(lrint)(x) == want);
            CHECK(FN(llrint)(x) == want);
            EXACT(FN(round)(x), away);
            CHECK(FN(lround)(x) == away);
            CHECK(FN(llround)(x) == away);
            EXACT(FN(roundeven)(x), negative ? -2 : 2);
            EXACT(FN(trunc)(x), negative ? -2 : 2);
            EXACT(FN(floor)(x), negative ? -3 : 2);
            EXACT(FN(ceil)(x), negative ? -2 : 3);
        }
        EXACT(FN(ldexp)(1, MIN_EXP2-1), mode == FE_UPWARD ? tiny : 0);
        EXACT(FN(ldexp)(-1, MIN_EXP2-1), mode == FE_DOWNWARD ? -tiny : nz);
        EXACT(FN(rint)(3.5), mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? 3 : 4);
        EXACT(FN(ceil)(-0.25), nz);
        EXACT(FN(roundeven)(-0.5), nz);
    }
    fesetenv(&saved);
    errno = saved_errno;
}
#undef EXACT
#undef T
#undef U
#undef FN
#undef REF
#undef FRACTION
#undef MIN_EXP2
