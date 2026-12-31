/* Each conversion checks the value, exact stopping point and range status.
 * Separate the accepted prefix from the suffix so offsets need no strlen. */
#define PARSE(fn, prefix, suffix, base, expected, error) do { \
    const char *input = prefix suffix; \
    char *end = NULL; \
    errno = 0; \
    int match = fn(input, &end, base) == (expected); \
    CHECK_NAMED(match && end == input + sizeof(prefix)-1 && errno == (error), \
                #fn " " prefix suffix); \
} while (0)
#define CHECK_NAMED(ok, name) check(!!(ok), __LINE__, name)

static void integer_limits(void) {
    int saved = errno;
    CHECK(atoi("8388607") == INT_MAX);
    CHECK(atoi("-8388608") == INT_MIN);
    CHECK(atol("-2147483648") == LONG_MIN);
    CHECK(atoll("9223372036854775807") == LLONG_MAX);
    PARSE(strtol, "2147483647", "!", 10, LONG_MAX, 0);
    PARSE(strtol, "-2147483648", "", 10, LONG_MIN, 0);
    PARSE(strtol, "2147483648", "x", 10, LONG_MAX, ERANGE);
    PARSE(strtol, "-2147483649", "!", 10, LONG_MIN, ERANGE);
    PARSE(strtoul, "4294967295", "", 10, ULONG_MAX, 0);
    PARSE(strtoul, "4294967296", ";", 10, ULONG_MAX, ERANGE);
    PARSE(strtoul, "-4294967296", "!", 10, ULONG_MAX, ERANGE);
    PARSE(strtoul, "-1", "", 10, ULONG_MAX, 0);
    PARSE(strtoll, "9223372036854775807", "?", 10, LLONG_MAX, 0);
    PARSE(strtoll, "-9223372036854775808", "", 10, LLONG_MIN, 0);
    PARSE(strtoll, "9223372036854775808", "", 10, LLONG_MAX, ERANGE);
    PARSE(strtoll, "-9223372036854775809", "!", 10, LLONG_MIN, ERANGE);
    PARSE(strtoull, "18446744073709551615", "", 10, ULLONG_MAX, 0);
    PARSE(strtoull, "18446744073709551616", "!", 10, ULLONG_MAX, ERANGE);
    PARSE(strtoull, "-18446744073709551616", "", 10, ULLONG_MAX, ERANGE);
    PARSE(strtoull, "-1", "", 10, ULLONG_MAX, 0);
    PARSE(strtoll, "  -0X8000000000000000", "g", 0, LLONG_MIN, 0);
    PARSE(strtoull, "ffffffffffffffff", ":", 16, ULLONG_MAX, 0);
    PARSE(strtol, "99999999999999999999999999999999999", "end", 10, LONG_MAX, ERANGE);
    PARSE(strtoul, "-4294967295", "", 10, 1UL, 0);
    PARSE(strtoull, "-18446744073709551615", "", 10, 1ULL, 0);
    PARSE(strtoul, "0xff", "!", 16, 255, 0);
    PARSE(strtoull, "-0b1", "x", 2, ULLONG_MAX, 0);
    PARSE(strtoll, "0", "X", 0, 0, 0);
    PARSE(strtoul, "0", "b", 2, 0, 0);
    PARSE(strtol, "0", "89", 0, 0, 0);
    PARSE(strtoul, "0B101", "2", 0, 5, 0);
    PARSE(strtol, "+zZ", "!", 36, 1295, 0);
    PARSE(strtol, "", "", 10, 0, 0);
    PARSE(strtol, "", "  -", 0, 0, 0);
    PARSE(strtol, "", "  +x", 16, 0, 0);
    PARSE(strtol, "0", "x", 0, 0, 0);
    PARSE(strtol, "  -0", "Xg", 16, 0, 0);
    PARSE(strtoull, "0", "b2", 0, 0, 0);
    errno = saved;
}
#undef PARSE

#define REAL(fn, prefix, suffix, expected, error) do { \
    const char *input = prefix suffix; \
    char *end = NULL; \
    errno = 0; \
    long double value = fn(input, &end); \
    long double want = (expected); \
    int status = errno; \
    int match = isnan(want) ? isnan(value) : \
        value == want && !!signbit(value) == !!signbit(want); \
    CHECK_NAMED(match && end == input + sizeof(prefix)-1 && status == (error), \
                #fn " " prefix suffix); \
} while (0)

static void real_limits(void) {
    fenv_t env;
    fegetenv(&env);
    int saved = errno;
    fesetenv(FE_DFL_ENV);
    REAL(strtof, "0x1.fffffep127", "!", 0x1.fffffep127f, 0);
    REAL(strtof, "0x1p128", "", INFINITY, ERANGE);
    REAL(strtof, "-1e9999", "!", -INFINITY, ERANGE);
    REAL(strtof, "0x1p-126", "", 0x1p-126f, 0);
    REAL(strtof, "0x1p-149", "!", 0x1p-149f, ERANGE);
    REAL(strtof, "-0x1p-150", "", -0.0, ERANGE);
    REAL(strtof, "3.4028234663852886e38", "", 0x1.fffffep127f, 0);
    REAL(strtof, "1.1754943508222875e-38", "", 0x1p-126f, 0);
    REAL(strtof, "1.401298464324817e-45", "", 0x1p-149f, ERANGE);
    REAL(strtof, "1.00000005960464477539062499", "", 1, 0);
    REAL(strtof, "1.000000059604644775390625", "", 1, 0);
    REAL(strtof, "1.00000005960464477539062501", "", 0x1.000002p0f, 0);
    REAL(strtof, "0x1.ffffffp127", "", INFINITY, ERANGE);
    REAL(strtof, "0x1.000001p-150", "", 0x1p-149f, ERANGE);
    REAL(strtof, "16777217", "", 16777216, 0);
    REAL(strtof, "16777219", "", 16777220, 0);
    REAL(strtof, "-0.0", "e+", -0.0, 0);
    REAL(strtof, "", " +.", 0, 0);
    REAL(strtof, "NaN(tag_1)", "!", NAN, 0);
    REAL(strtod, "0x1.fffffffffffffp1023", "", 0x1.fffffffffffffp1023, 0);
    REAL(strtod, "1.7976931348623157e308", "!", 0x1.fffffffffffffp1023, 0);
    REAL(strtod, "0x1p1024", "", INFINITY, ERANGE);
    REAL(strtod, "0x1p-1022", "", 0x1p-1022, 0);
    REAL(strtod, "0x1p-1074", "!", 0x1p-1074, ERANGE);
    REAL(strtod, "4.9406564584124654e-324", "", 0x1p-1074, ERANGE);
    REAL(strtod, "-0x1p-1075", "", -0.0, ERANGE);
    REAL(strtod, "9007199254740993", "", 9007199254740992.0, 0);
    REAL(strtod, "9007199254740995", "", 9007199254740996.0, 0);
    REAL(strtod, "  +1.25", "e-", 1.25, 0);
    REAL(strtod, "", "  -.", 0, 0);
    REAL(strtod, "nan", "(unfinished", NAN, 0);
    REAL(strtold, " -InFiNiTy", "!", -INFINITY, 0);
    REAL(strtold, "-1e99999999999", ";", -INFINITY, ERANGE);
    REAL(strtold, "-1e-99999999999", "", -0.0, ERANGE);
    REAL(strtold, "-0e100000", "", -0.0, 0);
    // A nonzero digit beyond the retained significand breaks a tie upward.
    static char decimal[830];
    const char halfway[] = "1.00000000000000011102230246251565404236316680908203125";
    memcpy(decimal, halfway, sizeof halfway-1);
    memset(decimal+sizeof halfway-1, '0', sizeof decimal-sizeof halfway);
    decimal[sizeof decimal-1] = 0;
    char *end = NULL;
    CHECK(strtod(decimal, &end) == 1 && end == decimal+sizeof decimal-1);
    decimal[sizeof decimal-2] = '1';
    CHECK(strtod(decimal, &end) == 0x1.0000000000001p0 && end == decimal+sizeof decimal-1);
    const char halfway_f[] = "1.000000059604644775390625";
    memcpy(decimal, halfway_f, sizeof halfway_f-1);
    memset(decimal+sizeof halfway_f-1, '0', sizeof decimal-sizeof halfway_f);
    CHECK(strtof(decimal, &end) == 1 && end == decimal+sizeof decimal-1);
    decimal[sizeof decimal-2] = '1';
    CHECK(strtof(decimal, &end) == 0x1.000002p0f && end == decimal+sizeof decimal-1);
    errno = saved;
    fesetenv(&env);
}
#undef REAL
#undef CHECK_NAMED

static void string_edges(void) {
    char empty[] = "", s[] = "aaabaaa", embedded[] = "ab\0cd";
    char high[] = {(char)0xff, (char)0x80, 0};
    char raw[] = {'a', 'b', 'c'};
    char out[10];
    CHECK(strlen(embedded) == 2 && strnlen(embedded, 9) == 2);
    CHECK(strnlen(raw, sizeof raw) == 3 && strnlen(s, 0) == 0);
    CHECK(strcpy(out, empty) == out && !out[0]);
    CHECK(strchr(empty, 0) == empty && strrchr(empty, 0) == empty);
    CHECK(strchrnul(s, 'z') == s+7 && strchrnul(s, 'b') == s+3);
    CHECK(!strchr(embedded, 'c') && memchr(embedded, 'c', 5) == embedded+3);
    CHECK(strchr(high, 255) == high && strrchr(high, 128) == high+1);
    CHECK(strrchr(s, 0) == s+7 && !strrchr(s, 'x'));
    CHECK(strcmp(high, "a") > 0 && strncmp("a", high, 1) < 0);
    CHECK(!strncmp("a", "z", 0) && !strncasecmp("a", "z", 0));
    CHECK(!strncmp(raw, "abcd", 3) && !strncasecmp(raw, "ABCD", 3));
    CHECK(strcasecmp("aB", "Abc") < 0 && strncasecmp("AbC", "abD", 3) < 0);
    CHECK(strstr(empty, "") == empty && !strstr(empty, "a"));
    CHECK(strstr(s, "aab") == s+1 && strstr(s, "baaa") == s+3);
    CHECK(!strstr(s, "aaabaaaa") && !strstr(s, "aaac"));
    CHECK(strspn(s, "") == 0 && strcspn(s, "") == 7);
    CHECK(strspn(empty, "abc") == 0 && strcspn(empty, "a") == 0);
    CHECK(strspn(s, "aaaa") == 3 && strcspn(s, "b") == 3);
    CHECK(strpbrk(s, "zb") == s+3 && !strpbrk(s, "") && !strpbrk(empty, "a"));

    memset(out, '#', sizeof out);
    char *d = out+1;
    CHECK(stpcpy(d, empty) == d && !*d && d[1] == '#');
    CHECK(stpcpy(d, "abc") == d+3 && !memcmp(d, "abc\0#", 5));
    CHECK(strncat(d, "X", 0) == d && !memcmp(d, "abc\0#", 5));
    CHECK(strncat(d, raw, 3) == d && !memcmp(d, "abcabc\0#", 8));
    CHECK(strcat(d, "") == d && !memcmp(d, "abcabc\0#", 8));
    memset(d, '#', 8);
    CHECK(strncpy(d, "x", 0) == d && d[0] == '#');
    CHECK(stpncpy(d, "x", 0) == d && d[0] == '#');
    CHECK(strncpy(d, raw, 3) == d && !memcmp(d, "abc#", 4));
    CHECK(stpncpy(d, "xyz", 3) == d+3 && !memcmp(d, "xyz#", 4));
    CHECK(stpncpy(d, "q", 5) == d+1 && !memcmp(d, "q\0\0\0\0#", 6));
    CHECK(strncpy(d, empty, 8) == d && !memcmp(d, "\0\0\0\0\0\0\0", 8));
    CHECK(out[0] == '#' && out[9] == '#');
    char *copy = strdup(s);
    CHECK(copy && !strcmp(copy, s));
    if (copy) {
        copy[0] = 'z';
        CHECK(s[0] == 'a');
        free(copy);
    }
    copy = strdup(empty);
    CHECK(copy && !copy[0]);
    free(copy);
    copy = strndup(raw, 3);
    CHECK(copy && !memcmp(copy, "abc", 4));
    free(copy);
    copy = strndup(s, 0);
    CHECK(copy && !copy[0]);
    free(copy);
    char tokens[] = ",;ab;;c,;", only[] = ";;;", single[] = "x,y";
    CHECK(!strtok(only, ";"));
    CHECK(strtok(tokens, ",;") == tokens+2 && !strcmp(tokens+2, "ab"));
    CHECK(strtok(NULL, ";,") == tokens+6 && !strcmp(tokens+6, "c"));
    CHECK(!strtok(NULL, ",;"));
    CHECK(strtok(single, "") == single && !strcmp(single, "x,y"));
    CHECK(!strtok(NULL, ""));
    CHECK(memcpy(out, raw, 0) == out && out[0] == '#');
    CHECK(memmove(raw, raw, 3) == raw && !memcmp(raw, "abc", 3));
    CHECK(memmove(raw+1, raw, 0) == raw+1 && !memcmp(raw, "abc", 3));

    // Cross both low-byte and low-word wrap points on a 24-bit target.
    char *long_s = malloc(65539);
    CHECK(long_s != NULL);
    if (!long_s) return;
    memset(long_s, 'a', 65538);
    long_s[65538] = 0;
    static const int lengths[] = {255, 256, 257, 65535, 65536, 65537};
    for (unsigned i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
        sample = lengths[i];
        long_s[sample] = 'b';
        long_s[sample+1] = 0;
        CHECK(strlen(long_s) == (size_t)sample+1);
        CHECK(strnlen(long_s, sample) == (size_t)sample);
        CHECK(strchr(long_s, 'b') == long_s+sample);
        CHECK(strrchr(long_s, 'b') == long_s+sample);
        CHECK(memchr(long_s, 'b', sample+1) == long_s+sample);
        long_s[sample] = long_s[sample+1] = 'a';
    }
    free(long_s);
}

static int filled(const unsigned char *p, size_t n, unsigned char byte) {
    for (size_t i = 0; i < n; ++i)
        if (p[i] != byte) return 0;
    return 1;
}

// Fixed permutations make each failure reproducible without using rand().
static void fragmented_heap(void) {
    enum { SLOTS = 32 };
    unsigned char *p[SLOTS] = {0};
    size_t sizes[SLOTS] = {0};
    for (int round = 0; round < 24; ++round) {
        for (int j = 0; j < SLOTS; ++j) {
            int i = (j*13 + round*7) % SLOTS;
            sample = round*SLOTS + i;
            if (p[i] && (round+i)%3 == 0) {
                free(p[i]);
                p[i] = NULL;
                sizes[i] = 0;
                continue;
            }
            size_t n = 1 + (round*193 + i*73) % 521;
            size_t keep = sizes[i] < n ? sizes[i] : n;
            unsigned char *q = realloc(p[i], n);
            CHECK(q != NULL);
            if (!q) goto cleanup;
            p[i] = q;
            CHECK(filled(q, keep, i+1));
            memset(q, i+1, n);
            sizes[i] = n;
        }
        for (int i = 0; i < SLOTS; ++i) {
            sample = round*SLOTS + i;
            if (p[i]) CHECK(filled(p[i], sizes[i], i+1));
        }
    }
cleanup:
    for (int i = 0; i < SLOTS; ++i) free(p[i]);
}

static void heap_stress(void) {
    // Zero-size allocations can legally return NULL or a freeable pointer.
    free(malloc(0));
    free(calloc(0, SIZE_MAX));
    free(calloc(SIZE_MAX, 0));
    unsigned char *p = malloc(SIZE_MAX);
    CHECK(!p);
    free(p);
    p = calloc(4096, 4096);  // product wraps to zero in 24 bits
    CHECK(!p);
    free(p);
    p = calloc(65537, 256);  // product wraps to a small nonzero size
    CHECK(!p);
    free(p);
    p = calloc(257, 3);
    CHECK(p && filled(p, 771, 0));
    if (p) {
        memset(p, 0xa5, 771);
        unsigned char *q = realloc(p, SIZE_MAX);
        CHECK(!q);
        if (!q) CHECK(filled(p, 771, 0xa5));
        free(q ? q : p);
    }

    // Verify a full 16-bit count of zero does not skip clearing or copying.
    p = calloc(256, 256);
    CHECK(p && filled(p, 65536, 0));
    if (p) {
        memset(p, 0x5a, 65536);
        unsigned char *q = realloc(p, 65537);
        CHECK(q != NULL);
        if (q) {
            CHECK(filled(q, 65536, 0x5a));
            q[65536] = 0xff;
            p = q;
            q = realloc(p, 255);
            CHECK(q != NULL);
            if (q) {
                CHECK(filled(q, 255, 0x5a));
                p = q;
            }
        }
        free(p);
    }

    // Exhaust the fixed application heap, bounded by the 448 KiB RAM map.
    enum { CHUNK = 4096, CAP = 112 };
    unsigned char *blocks[CAP];
    int count = 0;
    while (count < CAP && (p = malloc(CHUNK)) != NULL) {
        memset(p, count+1, CHUNK);
        blocks[count++] = p;
    }
    CHECK(count >= 4 && count < CAP);
    if (count >= 4 && count < CAP) {
        unsigned char *q = realloc(blocks[0], CHUNK*2);
        CHECK(!q);
        if (q) blocks[0] = q;
        free(blocks[2]);
        free(blocks[1]);
        blocks[1] = blocks[2] = NULL;
        // Only a merged hole can satisfy this request.
        p = malloc(CHUNK*2);
        CHECK(p != NULL);
        if (p) memset(p, 0xfe, CHUNK*2);
        free(p);
    }
    for (sample = 0; sample < count; ++sample) {
        if (blocks[sample]) CHECK(filled(blocks[sample], CHUNK, sample+1));
        free(blocks[sample]);
    }
    sample = -1;
    // Recover the same payload capacity as a single contiguous allocation.
    if (count) {
        p = malloc((size_t)count*CHUNK);
        CHECK(p != NULL);
        free(p);
    }
}
