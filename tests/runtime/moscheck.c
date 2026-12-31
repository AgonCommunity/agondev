#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Only run on the runner's disposable card. Close each marker before
 * proceeding so _Exit and abort need not flush any streams. */
static const char *path;
static int cookie;
static void mark(const char *text) {
    FILE *f = fopen(path, "ab");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}
static void first(void) { mark("A"); }
static void added(void) { mark("N"); }
static void last(void) {
    mark("Z");
    if (atexit(added)) mark("!");
}
static void status(int code, void *arg) {
    char text[16];
    snprintf(text, sizeof text, "%d%s", code, arg == &cookie ? "C" : "?");
    mark(text);
}
static void quick_first(void) { mark("Q"); }
static void quick_last(void) { mark("R"); }
static void footer(void) { puts("closed"); }

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    const char *mode = argv[1];
    if (!strcmp(mode, "copy")) {
        if (argc != 3 || strcmp(argv[2], "two words") ||
            stdin->fhandle == FH_STDIN || stdout->fhandle == FH_STDOUT) return 1;
        if (atexit(footer)) return 1;
        printf("[%s]\n", argv[2]);
        int c;
        while ((c = getchar()) != EOF) putchar(c);
        if (feof(stdin) && !ferror(stdin)) puts(":end");
        return 0;
    }
    if (!strcmp(mode, "append")) {
        puts("appended");
        return 0;
    }
    if (!strcmp(mode, "streams")) {
        if (freopen("input.txt", "r", stdin) != stdin ||
            freopen("out.txt", "w", stdout) != stdout ||
            freopen("err.txt", "w", stderr) != stderr) return 1;
        char line[16];
        if (fgets(line, sizeof line, stdin)) fprintf(stdout, "first=%s", line);
        fprintf(stderr, "error\n");
        fwrite("block\n", 2, 3, stderr);
        if (freopen("other.txt", "w", stdout) != stdout) return 1;
        printf("second\n");
        fclose(stdin);
        fclose(stdout);
        fclose(stderr);
        return 0;
    }

    if (strcmp(mode, "normal") && strcmp(mode, "exit") &&
        strcmp(mode, "quick") && strcmp(mode, "direct") && strcmp(mode, "aborted")) return 1;
    path = mode;
    FILE *trace = fopen(mode, "wb");
    if (!trace) return 1;
    fputs("M", trace);
    fclose(trace);
    if (atexit(first) || atexit(first) || on_exit(status, &cookie) || atexit(last) ||
        at_quick_exit(quick_first) || at_quick_exit(quick_last)) {
        mark("!");
        return 1;
    }
    if (!strcmp(mode, "aborted")) abort();
    if (!strcmp(mode, "quick")) quick_exit(0);
    if (!strcmp(mode, "exit")) exit(1);
    if (!strcmp(mode, "direct")) _Exit(0);
    return 0;
}
