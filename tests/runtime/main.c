#include <ctype.h>
#include <errno.h>
#include <fenv.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static FILE *report;
static int checks, failures, sample;
static const char *group;

static void check(int ok, int line, const char *expr) {
    ++checks;
    if (ok) return;
    if (++failures <= 20) {
        printf("FAIL %s:%d [%d] %s\n", group, line, sample, expr);
        if (report) fprintf(report, "FAIL %s:%d [%d] %s\n", group, line, sample, expr);
    }
}
#define CHECK(x) check(!!(x), __LINE__, #x)
#define RUN(fn) do { group = #fn; sample = -1; printf("%s\n", group); \
    if (report) fprintf(report, "%s\n", group); fn(); } while (0)

extern int byte_ctz(int);
extern int byte_muls(int);
extern int byte_mulu(int);
static void runtime(void) {
    CHECK(sizeof(int) == 3 && sizeof(void *) == 3 && sizeof(double) == 8);
    for (sample = 0; sample < 256; ++sample) {
        int n = 0;
        while (n < 8 && !(sample & (1 << n))) ++n;
        CHECK(byte_ctz(sample) == n);
        // Multiply by -3 modulo 256 without using a multiply as the oracle.
        int packed = (sample << 8) | 253;
        int expected = (-sample - (sample << 1)) & 255;
        CHECK(byte_muls(packed) == expected);
        CHECK(byte_mulu(packed) == expected);
    }
}

struct operation {
    const char *name;
    void (*run)(const unsigned char *, unsigned char *);
    const unsigned char *data;
    unsigned char count, stride, size;
};
#include "integer.h"

static void integers(void) {
    for (unsigned i = 0; i < sizeof operations / sizeof operations[0]; ++i) {
        const struct operation *op = operations + i;
        const unsigned char *row = op->data;
        for (sample = 0; sample < op->count; ++sample, row += op->stride) {
            unsigned char result[9];
            const unsigned char *expected = row + op->stride - op->size;
            // Poison each byte so a missing or partial store cannot pass.
            for (int j = 0; j < op->size; ++j) result[j] = ~expected[j];
            result[op->size] = 0xA5;
            op->run(row, result);
            int ok = result[op->size] == 0xA5 && !memcmp(result, expected, op->size);
            check(ok, __LINE__, op->name);
            if (!ok && failures <= 20) {
                for (int j = 0; j <= op->size; ++j) {
                    unsigned want = j == op->size ? 0xA5 : expected[j];
                    if (result[j] == want) continue;
                    printf("byte %d: expected %02X got %02X\n", j, want, (unsigned)result[j]);
                    if (report) fprintf(report, "byte %d: expected %02X got %02X\n",
                                        j, want, (unsigned)result[j]);
                    break;
                }
            }
        }
    }
}

static void characters(void) {
    for (sample = -1; sample < 256; ++sample) {
        int c = sample;
        int upper = c >= 'A' && c <= 'Z', lower = c >= 'a' && c <= 'z';
        int digit = c >= '0' && c <= '9', graph = c >= 33 && c <= 126;
        CHECK(!!isupper(c) == upper);
        CHECK(!!islower(c) == lower);
        CHECK(!!isdigit(c) == digit);
        CHECK(!!isalpha(c) == (upper || lower));
        CHECK(!!isalnum(c) == (upper || lower || digit));
        CHECK(!!isgraph(c) == graph);
        CHECK(!!isprint(c) == (graph || c == ' '));
        CHECK(!!ispunct(c) == (graph && !upper && !lower && !digit));
        CHECK(!!isblank(c) == (c == ' ' || c == '\t'));
        CHECK(!!isspace(c) == (c == ' ' || (c >= 9 && c <= 13)));
        CHECK(!!iscntrl(c) == ((c >= 0 && c < 32) || c == 127));
        CHECK(!!isxdigit(c) == (digit || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')));
        CHECK(tolower(c) == (upper ? c + 32 : c));
        CHECK(toupper(c) == (lower ? c - 32 : c));
    }
}

static void memory(void) {
    unsigned char b[10] = {0}, src[] = {0, 255, 128, 1};
    CHECK(memset(b+1, 42, 8) == b+1 && !b[0] && !b[9] && b[8] == 42);
    CHECK(memcpy(b+2, src, 4) == b+2 && b[3] == 255 && b[5] == 1);
    CHECK(memchr(b, 255, 3) == NULL && memchr(b, -1, 6) == b+3);
    CHECK(memcmp(b+2, src, 4) == 0 && memcmp(b+3, b+4, 1) > 0);
    CHECK(memmove(b+3, b+2, 4) == b+3 && !memcmp(b+3, src, 4));
    CHECK(memmove(b+2, b+3, 4) == b+2 && !memcmp(b+2, src, 4));
    CHECK(memset(b, 1, (0)) == b && !b[0]);
    CHECK(!memcmp(b, b+1, 0) && !memchr(b, 0, 0));
}

static void strings(void) {
    char b[32] = {0}, s[] = "ababa", words[] = ",one,,two,";
    CHECK(strlen("") == 0 && strlen(s) == 5 && strnlen(s, 3) == 3);
    CHECK(strcpy(b, "ab") == b && strcat(b, "cd") == b && !strcmp(b, "abcd"));
    CHECK(strncat(b, "efg", 2) == b && !strcmp(b, "abcdef"));
    CHECK(strncpy(b, "x", 4) == b && b[0] == 'x' && !b[1] && !b[3] && b[4] == 'e');
    CHECK(strncmp("abc", "abd", 2) == 0 && strcmp("a", "ab") < 0);
    CHECK(!strcasecmp("AgON", "agon"));
    CHECK(strchr(s, 'b') == s+1 && strrchr(s, 'b') == s+3);
    CHECK(strchr(s, 0) == s+5 && !strchr(s, 'z'));
    CHECK(strstr(s, "bab") == s+1 && strstr(s, "") == s && !strstr(s, "abb"));
    CHECK(strspn(s, "ab") == 5 && strcspn(s, "b") == 1);
    char *p = strtok(words, ",");
    CHECK(p && !strcmp(p, "one"));
    p = strtok(NULL, ",");
    CHECK(p && !strcmp(p, "two"));
    CHECK(!strtok(NULL, ","));
    p = strndup(s, 3);
    CHECK(p && !strcmp(p, "aba"));
    free(p);
}

static void numbers(void) {
    char *end, bad[] = "xyz";
    CHECK(atoi(" -42") == -42 && atol("12345678") == 12345678L);
    CHECK(strtol(" -0x2a!", &end, 0) == -42 && *end == '!');
    CHECK(strtoul("077", NULL, 0) == 63);
    CHECK(strtol(bad, &end, 10) == 0 && end == bad);
    CHECK(strtoll("-4294967297", NULL, 10) == -4294967297LL);
    CHECK(strtoull("100000000", NULL, 16) == 4294967296ULL);
    errno = 0;
    CHECK(strtol("2147483648", NULL, 10) == LONG_MAX && errno == ERANGE);
    CHECK(strtof("1.25x", &end) == 1.25f && *end == 'x');
    CHECK(strtod("-2.5", NULL) == -2.5);
    CHECK(abs(-123) == 123 && labs(-9999999L) == 9999999L);
    CHECK(llabs(-4294967297LL) == 4294967297LL);
    div_t d = div(-17, 5);
    CHECK(d.quot == -3 && d.rem == -2);
    ldiv_t l = ldiv(10000000L, 3);
    CHECK(l.quot == 3333333L && l.rem == 1);
    srand(123);
    int first = rand();
    srand(123);
    CHECK(first >= 0 && first <= RAND_MAX && first == rand());
}

static int compare(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static void algorithms(void) {
    int a[] = {2, INT_MAX, -3, 2, INT_MIN}, key = -3;
    qsort(a, 5, sizeof(int), compare);
    CHECK(a[0] == INT_MIN && a[1] == -3 && a[2] == 2 && a[3] == 2 && a[4] == INT_MAX);
    CHECK(bsearch(&key, a, 5, sizeof(int), compare) == a+1);
    key = 0;
    CHECK(!bsearch(&key, a, 5, sizeof(int), compare));
}

static void heap(void) {
    unsigned char *p = calloc(8, 2);
    CHECK(p != NULL);
    if (!p) return;
    for (sample = 0; sample < 16; ++sample) {
        CHECK(p[sample] == 0);
        p[sample] = sample + 1;
    }
    unsigned char *q = realloc(p, 64);
    CHECK(q != NULL);
    if (!q) { free(p); return; }
    for (sample = 0; sample < 16; ++sample) CHECK(q[sample] == sample + 1);
    free(q);
    free(NULL);
    p = malloc(16);
    CHECK(p != NULL);
    free(p);
}

static void formats(void) {
    char b[32] = {0};
    int i = 0;
    unsigned x = 0;
    CHECK(sprintf(b, "%04d:%s:%X", -7, "ok", 42u) == 10 && !strcmp(b, "-007:ok:2A"));
    b[4] = '!';
    CHECK(snprintf(b, 4, "%s", "hello") == 5 && !memcmp(b, "hel\0!", 5));
    CHECK(sscanf("-12 ff", "%d %x", &i, &x) == 2 && i == -12 && x == 255);
}
#define T float
#define U uint32_t
#define FN(x) x##f
#define REF(f,d) f
#define FRACTION 23
#define MIN_EXP2 (-149)
#include "math_cases.h"

#define T double
#define U uint64_t
#define FN(x) x
#define REF(f,d) d
#define FRACTION 52
#define MIN_EXP2 (-1074)
#include "math_cases.h"

#define T long double
#define U uint64_t
#define FN(x) x##l
#define REF(f,d) d
#define FRACTION 52
#define MIN_EXP2 (-1074)
#include "math_cases.h"

static void maths(void) {
    CHECK(fabs(-1.5) == 1.5 && fabsf(-2.5f) == 2.5f);
    CHECK(floor(-1.25) == -2 && ceil(-1.25) == -1);
    CHECK(sqrt(81) == 9 && sqrtf(4) == 2);
    CHECK(fmod(7.5, 2) == 1.5);
    CHECK(sin(0) == 0 && cos(0) == 1);
    CHECK(fabs(sqrt(2) - 1.4142135623730951) < 1e-12);
}

static void calendar(void) {
    time_t t = 0;
    struct tm *p = gmtime(&t);
    CHECK(p && p->tm_year == 70 && p->tm_mon == 0 && p->tm_mday == 1 && p->tm_wday == 4);
    t = 951782400UL;
    p = gmtime(&t);
    CHECK(p && p->tm_year == 100 && p->tm_mon == 1 && p->tm_mday == 29 && p->tm_yday == 59);
    CHECK(difftime(120, 30) == 90);
}

/* Only run on the disposable SD card created by run.py. */
static void files(void) {
    const unsigned char bytes[] = {0, 255, 13, 10};
    unsigned char b[6] = {0};
    FILE *f = fopen("data.bin", "wb");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fwrite(bytes, 2, 2, f) == 2);
    CHECK(fclose(f) == 0);
    f = fopen("data.bin", "rb");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fread(b, 2, 3, f) == 2 && !memcmp(b, bytes, 4));
    CHECK(feof(f) && !ferror(f));
    clearerr(f);
    CHECK(!feof(f) && !ferror(f));
    rewind(f);
    CHECK(fgetc(f) == 0 && fgetc(f) == 255);
    CHECK(ungetc('x', f) == 'x');
    CHECK(fread(b, 1, 2, f) == 2 && b[0] == 'x' && b[1] == 13);
    CHECK(fgetc(f) == 10 && fgetc(f) == EOF && feof(f));
    CHECK(fclose(f) == 0);
    CHECK(remove("data.bin") == 0);
}

static jmp_buf env;
static void jumps(void) {
    switch (setjmp(env)) {
    case 0: longjmp(env, 42);
    case 42: CHECK(1); break;
    default: CHECK(0);
    }
}

#include "boundaries.h"
#include "mos_io.h"

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "report")) {
        report = fopen("result.txt", "w");
        if (!report) {
            puts("Cannot open result.txt");
            return 1;
        }
    }
    RUN(runtime);
    RUN(integers);
    RUN(characters);
    RUN(memory);
    RUN(strings);
    RUN(numbers);
    RUN(algorithms);
    RUN(heap);
    RUN(integer_limits);
    RUN(real_limits);
    RUN(string_edges);
    RUN(fragmented_heap);
    RUN(heap_stress);
    RUN(formats);
    RUN(maths);
    RUN(math_testsf);
    RUN(math_tests);
    RUN(math_testsl);
    RUN(calendar);
    RUN(jumps);
    if (report) {
        RUN(files);
        RUN(positioning);
        RUN(text_io);
        RUN(eof_io);
        if (argc > 2 && !strcmp(argv[2], "fat32")) RUN(fat_growth);
    }
    printf("DONE %d checks %d failures\n", checks, failures);
    if (report) {
        fprintf(report, "DONE %d checks %d failures\n", checks, failures);
        fclose(report);
    }
    return failures != 0;
}
