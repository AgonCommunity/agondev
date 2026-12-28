# printf regression application

Run `make libraries` at the repository root, put the checkout’s `release/bin`
first on PATH, then run `make` here. Run `bin/test.bin` under MOS.
The expected console output is

```text
console 42
stream 42
v:42
v:42
@PASS
DONE
```

The two identical lines exercise vprintf and vfprintf. The application checks
return counts, truncation, termination, variadic arguments and binary64
formatting. A failed check prints its expression and the program returns 1.

Agon uses the upstream nanoprintf header with configuration in
`src/libc/nanoprintf.c` and stdio adapters in `src/libc/printf.c`.
The default %a conversion prints all 13 binary64 fraction digits.
Use an explicit precision when the number of digits matters.
