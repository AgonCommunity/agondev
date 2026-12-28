#include <limits.h>
#include <stdio.h>
#include <stdarg.h>
#include "nanoprintf.h"

static void console_putc(int c, void *ctx) {
  (void)ctx;
  putchar(c);
}

static void stream_putc(int c, void *ctx) {
  fputc(c, (FILE *)ctx);
}

int vprintf(const char *format, va_list vlist) {
  return npf_vpprintf(console_putc, NULL, format, vlist);
}

int printf(const char *format, ...) {
  va_list va;
  va_start(va, format);
  const int rv = vprintf(format, va);
  va_end(va);
  return rv;
}

int fprintf(FILE *stream, const char *format, ...) {
  va_list va;
  va_start(va, format);
  const int rv = vfprintf(stream, format, va);
  va_end(va);
  return rv;
}

int vfprintf(FILE *stream, const char *format, va_list vlist) {
  return npf_vpprintf(stream_putc, stream, format, vlist);
}

int vsprintf(char *buffer, const char *format, va_list vlist) {
  return vsnprintf(buffer, (size_t)INT_MAX, format, vlist);
}

int vsnprintf(char *buffer, size_t count, const char *format, va_list va) {
  return npf_vsnprintf(buffer, count, format, va);
}

int sprintf(char *buffer, const char *format, ...) {
  va_list va;
  va_start(va, format);
  const int rv = vsprintf(buffer, format, va);
  va_end(va);
  return rv;
}

int snprintf(char *buffer, size_t bufsz, const char *format, ...) {
  va_list va;
  va_start(va, format);
  const int rv = vsnprintf(buffer, bufsz, format, va);
  va_end(va);
  return rv;
}
