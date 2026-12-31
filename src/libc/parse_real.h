#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/* Private template included once per translation unit. Keep enough digits
   to resolve every halfway case, then use a sticky bit for the rest.
   Binary32 needs at most 113 significant decimal digits (odd numerator
   below 2^25 times 5^150), binary64 at most 768. Space also covers
   the largest denominator and a normalization shift. */
#ifdef PARSE_BINARY32
typedef float Real;
typedef uint32_t Bits;
enum { PRECISION = 24, BIAS = 127, DEC_LIMIT = 128, HEX_LIMIT = 48,
       MIN_DEC = -45, MAX_DEC = 39, CAPACITY = 96 };
#define PARSE_NAME strtof
#define PARSE_INF HUGE_VALF
#define PARSE_NAN __builtin_nanf("")
#else
typedef long double Real;
typedef uint64_t Bits;
enum { PRECISION = 53, BIAS = 1023, DEC_LIMIT = 800, HEX_LIMIT = 300,
       MIN_DEC = -323, MAX_DEC = 309, CAPACITY = 480 };
#define PARSE_NAME strtold
#define PARSE_INF HUGE_VALL
#define PARSE_NAN __builtin_nanl("")
#endif

enum { MIN_NORMAL = 1 - BIAS, MIN_SUB = MIN_NORMAL - (PRECISION - 1) };
typedef struct { int n; unsigned char v[CAPACITY]; } Integer;
typedef union { Real value; Bits bits; } Number;

static void append(Integer *a, int base, int carry)
{
    for (int i=0;i<a->n;i++) {
        carry += a->v[i]*base;
        a->v[i] = carry;
        carry >>= 8;
    }
    if (carry) a->v[a->n++] = carry;
}

static int compare(const Integer *a, const Integer *b)
{
    if (a->n != b->n) return a->n - b->n;
    for (int i=a->n-1;i>=0;i--)
        if (a->v[i]!=b->v[i]) return a->v[i]-b->v[i];
    return 0;
}

static void subtract(Integer *a,const Integer *b)
{
    int borrow=0;
    for (int i=0;i<a->n;i++) {
        int d=a->v[i]-borrow-(i<b->n ? b->v[i] : 0);
        a->v[i]=d;
        borrow=d<0;
    }
    while (a->n && !a->v[a->n-1]) --a->n;
}

static Real range_error(int overflow)
{
    errno=ERANGE;
    return overflow ? PARSE_INF : 0;
}

static Real convert(Integer *a,int digits,long scale,int hex,int sticky)
{
    Integer b;
    b.n=1;
    b.v[0]=1;
    if (!a->n) return 0;
    int e=0;
    if (hex) {
        if (scale+4*digits > BIAS+4) return range_error(1);
        if (scale+4*digits < MIN_SUB) return range_error(0);
        e=(int)scale;
    } else {
        if (scale+digits > MAX_DEC) return range_error(1);
        if (scale+digits < MIN_DEC) return range_error(0);
        while (scale>0) { append(a,10,0); --scale; }
        while (scale<0) { append(&b,10,0); ++scale; }
    }
    /* Normalize a/b to [1,2). */
    if (compare(a,&b)<0) {
        do { append(a,2,0); --e; } while (compare(a,&b)<0);
    } else {
        do { append(&b,2,0); ++e; } while (compare(a,&b)>=0);
        append(a,2,0);
        --e;
    }
    if (e > BIAS) return range_error(1);
    if (e < MIN_SUB-1) return range_error(0);
    int keep=e < MIN_NORMAL ? e-MIN_SUB+1 : PRECISION;
    Bits sig=0;
    for (int i=0;i<keep;i++) {
        sig <<= 1;
        if (compare(a,&b)>=0) { subtract(a,&b); ++sig; }
        append(a,2,0);
    }
    int guard=compare(a,&b);
    if (guard>0 || (!guard && (sticky || (sig&1)))) ++sig;
    /* The leading significand bit supplies one unit of biased exponent.
       A rounding carry can advance the exponent, including to infinity. */
    if (e >= MIN_NORMAL) sig += (Bits)(e-MIN_NORMAL) << (PRECISION-1);
    Bits exponent = sig >> (PRECISION-1);
    if (!exponent || exponent == 2*BIAS+1) errno=ERANGE;
    return (Number){.bits=sig}.value;
}

static int hex_digit(int c)
{
    c=tolower((unsigned char)c);
    return (c>='0' && c<='9') || (c>='a' && c<='f');
}

static int starts(const char *p,const char *s)
{
    while (*s) if (tolower((unsigned char)*p++)!=*s++) return 0;
    return 1;
}

Real PARSE_NAME(const char *start,char **end)
{
    const char *p=start;
    if (end) *end=(char *)start;
    while (isspace((unsigned char)*p)) ++p;
    int neg=*p=='-';
    if (neg || *p=='+') ++p;
    Real result;
    if (starts(p,"inf")) {
        p+=3;
        if (starts(p,"inity")) p+=5;
        result=PARSE_INF;
    } else if (starts(p,"nan")) {
        p+=3;
        if (*p=='(') {
            const char *q=p+1;
            while (isalnum((unsigned char)*q) || *q=='_') ++q;
            if (*q==')') p=q+1;
        }
        result=PARSE_NAN;
    } else {
        Integer a;
        a.n=0;
        int hex=p[0]=='0' && (p[1]=='x' || p[1]=='X') && (hex_digit((unsigned char)p[2]) ||
                    (p[2]=='.' && hex_digit((unsigned char)p[3])));
        if (hex) p+=2;
        long scale=0;
        int point=0,digits=0,any=0,sticky=0;
        for (;;++p) {
            if (*p=='.' && !point) { point=1; continue; }
            int c=tolower((unsigned char)*p);
            if (!(hex ? hex_digit(c) : isdigit(c))) break;
            int d=c<='9' ? c-'0' : c-'a'+10;
            any=1;
            scale-=point;
            if (!digits && !d) continue;
            if (digits<(hex ? HEX_LIMIT : DEC_LIMIT)) {
                append(&a,hex ? 16 : 10,d);
                ++digits;
            } else {
                ++scale;
                sticky|=d;
            }
        }
        if (!any) return 0;
        if (hex) scale*=4;
        if (tolower((unsigned char)*p)==(hex ? 'p' : 'e')) {
            const unsigned char *q=(const unsigned char *)p+1;
            int minus=*q=='-';
            if (minus || *q=='+') ++q;
            if (isdigit(*q)) {
                long n=0;
                do {
                    if (n<100000000L) n=n*10+(*q-'0');
                    ++q;
                } while (isdigit(*q));
                scale+=minus ? -n : n;
                p=(const char *)q;
            }
        }
        result=convert(&a,digits,scale,hex,sticky);
    }
    if (end) *end=(char *)p;
    return neg ? -result : result;
}
