#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(expr) do { if (!(expr)) { puts("@FAIL " #expr); ++failures; } } while (0)

static void check_variadic(const char *format, ...) {
    char buf[16];
    va_list args;

    va_start(args, format);
    CHECK(vsprintf(buf, format, args) == 5);
    va_end(args);
    CHECK(strcmp(buf, "v:42\n") == 0);

    va_start(args, format);
    CHECK(vsnprintf(buf, 4, format, args) == 5);
    va_end(args);
    CHECK(strcmp(buf, "v:4") == 0);

    va_start(args, format);
    CHECK(vprintf(format, args) == 5);
    va_end(args);

    va_start(args, format);
    CHECK(vfprintf(stdout, format, args) == 5);
    va_end(args);
}

int main(void) {
    char buf[64] = "abcdef";

    // Runtime sizes let us exercise intentional truncation without compiler warnings.
    volatile size_t one = 1, five = 5;
    CHECK(snprintf(NULL, 0, "%s%d", "abc", 42) == 5);
    CHECK(snprintf(buf, 0, "%d", 42) == 2 && buf[0] == 'a');
    CHECK(snprintf(buf, one, "%d", 42) == 2 && !buf[0] && buf[1] == 'b');
    CHECK(snprintf(buf, five, "%06d", 123) == 6);
    CHECK(strcmp(buf, "0001") == 0 && buf[5] == 'f');
    CHECK(sprintf(buf, "%#lx %*.*s %+d", 0xabcdefUL, 4, 2, "abc", 7) == 16);
    CHECK(strcmp(buf, "0xabcdef   ab +7") == 0);
    CHECK(printf("console %d\n", 42) == 11);
    CHECK(fprintf(stdout, "stream %d\n", 42) == 10);
    check_variadic("%s:%d\n", "v", 42);

    snprintf(buf, sizeof buf, "%.2f %.1e %g %.1a %d", 1.25, 12.0, 3.5, 1.5, 7);
    CHECK(strcmp(buf, "1.25 1.2e+01 3.5 0x1.8p+0 7") == 0);

    snprintf(buf, sizeof buf, "%.17g %.17Lg", 0x1p-1074, 0x1.fffffffffffffp1023L);

    CHECK(strcmp(buf, "4.9406564584124654e-324 1.7976931348623157e+308") == 0);
    snprintf(buf, sizeof buf, "%a %.2Le %.0Lf", 1.0 + 0x1p-52, 1.5L, 2.5L);
    CHECK(strcmp(buf, "0x1.0000000000001p+0 1.50e+00 2") == 0);

    snprintf(buf, sizeof buf, "%.2f %.17g %.17Lg %d",
             2.5f, 0x1.0000000000001p0, 0x1.0000000000001p0L, 17);
    CHECK(strcmp(buf, "2.50 1.0000000000000002 1.0000000000000002 17") == 0);
    snprintf(buf, sizeof buf, "%+.1Lf %.1Lf %.0Lf", -0.0L, 0.125L, 9.5L);
    CHECK(strcmp(buf, "-0.0 0.1 10") == 0);

    puts(failures ? "@FAILED" : "@PASS");
    puts("DONE");
    return failures != 0;
}
