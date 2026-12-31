/* Fixtures are supplied by run.py on its temporary SD card. */
static void positioning(void) {
    FILE *f = fopen("seek.bin", "rb");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(ftell(f) == 0 && fgetsize(f) == 65539);
    CHECK(fseek(f, 65535L, SEEK_SET) == 0);
    CHECK(ftell(f) == 65535L && fgetc(f) == 255);
    CHECK(ftell(f) == 65536L);
    CHECK(fseek(f, -2L, SEEK_CUR) == 0 && fgetc(f) == 254);
    CHECK(fseek(f, -1L, SEEK_END) == 0 && fgetc(f) == 2);
    CHECK(!feof(f) && ftell(f) == 65539L);
    CHECK(fgetc(f) == EOF && feof(f) && !ferror(f));
    CHECK(fseek(f, -1L, SEEK_SET) != 0 && feof(f));
    CHECK(ungetc(255, f) == 255 && !feof(f) && ftell(f) == 65538L);
    CHECK(fgetc(f) == 255 && fgetc(f) == EOF && feof(f));
    CHECK(fseek(f, 1L, SEEK_SET) == 0 && !feof(f));
    CHECK(fgetc(f) == 1 && ungetc('X', f) == 'X');
    CHECK(ftell(f) == 1);
    errno = 0;
    CHECK(fseek(f, -2L, SEEK_CUR) != 0 && errno == EINVAL);
    CHECK(fgetc(f) == 'X');
    CHECK(ungetc('Y', f) == 'Y');
    CHECK(fseek(f, 0L, SEEK_CUR) == 0 && fgetc(f) == 1);
    CHECK(fseek(f, -1L, SEEK_SET) != 0 && ftell(f) == 2);
    CHECK(fseek(f, -65540L, SEEK_END) != 0 && ftell(f) == 2);
    rewind(f);
    CHECK(ftell(f) == 0 && fgetc(f) == 0);
    CHECK(fclose(f) == 0);

    f = fopen("edit.bin", "w+b");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fwrite("abcde", 1, 5, f) == 5 && ftell(f) == 5);
    CHECK(fseek(f, 2L, SEEK_SET) == 0 && fputc('X', f) == 'X');
    rewind(f);
    char b[5];
    CHECK(fread(b, 1, 5, f) == 5 && !memcmp(b, "abXde", 5));
    CHECK(!feof(f) && ftell(f) == 5);
    CHECK(fclose(f) == 0);
    // Fab's directory backend can retain the size at open until reopened.
    f = fopen("edit.bin", "rb");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fgetsize(f) == 5 && fseek(f, 0L, SEEK_END) == 0);
    CHECK(!feof(f) && fgetc(f) == EOF && feof(f));
    rewind(f);
    unsigned char partial[6] = {0};
    CHECK(fread(partial, 2, 3, f) == 2 && !memcmp(partial, "abXd", 4));
    CHECK(feof(f) && !ferror(f));
    CHECK(fclose(f) == 0);
}

static void text_io(void) {
    FILE *f = fopen("mixed.txt", "r");
    CHECK(f != NULL);
    if (!f) return;
    char line[16];
    CHECK(fgets(line, 3, f) == line && !strcmp(line, "ab"));
    CHECK(fgets(line, sizeof line, f) == line && !strcmp(line, "\n"));
    long mark = ftell(f);
    CHECK(mark == 4);
    CHECK(fgets(line, sizeof line, f) == line && !strcmp(line, "c\n"));
    CHECK(fgetc(f) == '\r');
    CHECK(ungetc('X', f) == 'X' && fgetc(f) == 'X');
    CHECK(fgetc(f) == 'd');
    CHECK(fgetc(f) == '\r' && fgetc(f) == '\n');
    CHECK(fgetc(f) == 'e' && fgetc(f) == '\r' && !feof(f));
    CHECK(fgetc(f) == EOF && feof(f));
    CHECK(fseek(f, mark, SEEK_SET) == 0 && !feof(f));
    CHECK(fread(line, 1, 8, f) == 8 && !memcmp(line, "c\n\rd\r\ne\r", 8));
    CHECK(fclose(f) == 0);
    f = fopen("written.txt", "w");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fputc('\n', f) == '\n');
    CHECK(fputs("one\n", f) >= 0);
    CHECK(fprintf(f, "%s\n", "two") == 4);
    CHECK(fwrite("a\nb\n", 2, 2, f) == 2);
    CHECK(fflush(f) == 0 && !ferror(f));
    CHECK(fclose(f) == 0);
    f = fopen("raw.bin", "wb");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fwrite("test", 0, 4, f) == 0 && fwrite("test", 4, 0, f) == 0);
    CHECK(fwrite("\0\n\r\n", 2, 2, f) == 2);
    CHECK(fputc(255, f) == 255 && !feof(f));
    CHECK(fputc(-1, f) == 255 && !feof(f) && !ferror(f));
    CHECK(fclose(f) == 0);
}

static void eof_io(void) {
    FILE *f = fopen("empty.bin", "rb");
    CHECK(f != NULL);
    if (!f) return;
    char b[8] = "guard";
    CHECK(!feof(f) && !ferror(f));
    CHECK(fread(b, 0, 3, f) == 0 && fread(b, 3, 0, f) == 0 && !feof(f));
    CHECK(!fgets(b, sizeof b, f) && !strcmp(b, "guard") && feof(f));
    CHECK(fgetc(f) == EOF && feof(f) && !ferror(f));
    CHECK(ungetc(EOF, f) == EOF && feof(f));
    CHECK(ungetc(0, f) == 0 && !feof(f));
    CHECK(fgetc(f) == 0 && fgetc(f) == EOF && feof(f));
    clearerr(f);
    CHECK(!feof(f) && !ferror(f));
    CHECK(fread(b, 1, 1, f) == 0 && feof(f));
    rewind(f);
    CHECK(!feof(f) && !ferror(f));
    CHECK(fclose(f) == 0);
    f = fopen("input.txt", "r");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fgets(b, sizeof b, f) == b && !strcmp(b, "alpha\n"));
    CHECK(fgets(b, sizeof b, f) == b && !strcmp(b, "beta") && feof(f));
    CHECK(!fgets(b, sizeof b, f) && !strcmp(b, "beta"));
    CHECK(fclose(f) == 0);
}

// Test FatFS metadata after growth without closing or reopening the file.
static void fat_growth(void) {
    FILE *f = fopen("growth.bin", "w+b");
    CHECK(f != NULL);
    if (!f) return;
    CHECK(fwrite("abcde", 1, 5, f) == 5 && ftell(f) == 5);
    CHECK(fgetsize(f) == 5);
    CHECK(fseek(f, -1L, SEEK_END) == 0 && fgetc(f) == 'e');
    CHECK(!feof(f) && fgetc(f) == EOF && feof(f) && !ferror(f));
    rewind(f);
    unsigned char b[6];
    CHECK(fread(b, 2, 3, f) == 2 && !memcmp(b, "abcd", 4));
    CHECK(feof(f) && !ferror(f));
    CHECK(fclose(f) == 0);
}
