## Toolchain tests

These projects test specific aspects of the toolchain or the platform API. For examples how to program the Agon platform in C/C++, please look at one of the projects in the [examples](../release/examples) folder.

## Standard library regression tests

From the repository root, run `make check-libagon` for whole-archive link
coverage and `make check-runtime` for execution. The latter requires Python
3.8+ and Fab Agon Emulator with its firmware and SDL dummy drivers. If Fab
is outside PATH, supply the executable explicitly.

```sh
make check-runtime FAB="$HOME/source/fab-agon-emulator/fab-agon-emulator"
```

The runner boots the default platform firmware with a fresh temporary SD
directory. MOS launches suite.bin and multiple invocations of moscheck.bin
from /bin via autoexec.txt. Success requires all mandatory groups, a positive
check count, zero failures, matching SD files and a final MOS marker.
A crash, incomplete report, emulator exit or 30-second timeout
fails the command. The first 20 failures include group, source line,
sample (-1 if unused) and expression. All failures count. If the suite
hangs, look at the last group printed from the partial report.

### Optional FAT32 run

For a second run through the MOS FatFS implementation, install the optional
packages in an isolated Python environment. The runner creates a new 64 MiB
image in a temporary directory, never opens a physical disk and removes
the image on exit. Normal directory-backed runs need no extra packages.

```sh
python3 -m venv build/fat-env
. build/fat-env/bin/activate
python3 -m pip install 'pyfatfs==1.0.5' 'setuptools<81'
make check-runtime-fat32 FAB="$HOME/source/fab-agon-emulator/fab-agon-emulator"
```

### Physical Agon

Run `make runtime-tests`, copy `build/runtime/suite.bin` to the SD card's
bin directory and enter `suite` at the MOS prompt. This runs the console
suite without writing files. Reserve `suite report` and `moscheck` for the
runner. They require fixtures and can create, overwrite or delete files
in the current directory.

### Design and coverage

The suite links the checkout's libagon.a using the same target flags as
the library plus -fno-builtin so Clang keeps library calls. The ctz.src
adapter calls __bcttz directly for every byte, including zero. The
reference counts bits independently. Character tests compare all bytes
and EOF against ASCII ranges. The same adapter exercises both byte multiplication helpers directly,
since Clang can inline 8-bit multiplication.

#### Compiler runtime vectors

Both build targets use Python 3.8+ to run [integer.py](runtime/integer.py).
It creates build/runtime/integer.ll and integer.h. LLVM IR keeps each
operation at its intended width without C integer promotion. The C harness
passes little-endian inputs to separately compiled functions and compares
the output with Python's reference bytes. Each test also checks the first
byte after the result. Inspect the emitted helper references with
`release/bin/z80-none-elf-nm -u build/runtime/integer.o`. The backend may
inline operations or use different helpers as optimization changes.

The matrix covers 8, 16, 24, 32, 48 and 64 bits.

- Left, logical right and arithmetic right shifts at every valid distance.
- Low-width products, signed and unsigned division and remainder. Signed
  quotient truncates toward zero. Zero divisors and signed minimum divided
  by -1 are excluded because LLVM leaves them undefined.
- AND, OR, XOR, complement, population count, leading and trailing zero
  counts, bit reversal and every single-bit position. Zero counts on zero
  return the width. LLVM byte swap applies to 16, 32, 48 and 64 bits.
- Truncation, sign extension and zero extension between all applicable
  width pairs. Signed and unsigned conversions to and from float and
  double include fractional inputs and stay in range for integer results.

For a failure such as `[24] test_shl_48`, look up the zero-based row
24 in test_shl_48_data in build/runtime/integer.h. Each row holds the
input(s) followed by the expected result, least significant byte first.
The diagnostic identifies the first differing byte. Add new vectors in
integer.py so they survive a rebuild.

#### Math accuracy and special values

[runtime/math_cases.h](runtime/math_cases.h) runs against all 58 function
families in math.h. The groups math_testsf, math_tests and math_testsl
exercise binary32, binary64 and the long double binary64 aliases. The
suite saves and restores the floating-point environment and errno.

The checked-in [vectors](runtime/math_vectors.h) use exactly representable
inputs. Regenerate with `python3 tests/runtime/references.py` in a Python
environment with mpmath 1.3.0. Normal builds do not require mpmath.
The generator checks that 256-bit and 512-bit calculations round to the
same binary32 and binary64 answers. The regression budgets are 0 ULP
for sqrt, 8 for tgamma and 4 for the other reference vectors. These are
test thresholds for selected inputs, not worst-case accuracy guarantees.
Failures print the zero-based sample, function, expected and actual
IEEE encodings in hexadecimal and the allowed ULP distance.

Exact cases check both signs of zero, infinities, subnormal boundaries,
NaN handling by class, fused cancellation and selected exception flags.
Rounding samples 0 through 3 are nearest-even, toward zero, upward and
downward. The rounding tests include positive and negative ties, directed
underflow and the difference between nearbyint and rint. NaN payloads,
signaling NaNs and exhaustive correct rounding are outside this coverage.

#### Libc boundaries

[runtime/boundaries.h](runtime/boundaries.h) defines five groups. Failures
within these groups refer to lines in that header.

- integer_limits checks representable 24-bit atoi inputs, signed and
  unsigned 32/64-bit limits, overflow, base prefixes and end pointers.
- real_limits checks decimal and hexadecimal conversion, range errors,
  incomplete exponents, NaNs, signed zero, normal and subnormal limits,
  ties to even and significant digits beyond the parser's storage limit.
- string_edges checks empty and unterminated bounded inputs, embedded NUL,
  high bytes, padding, destination guards, tokenization and lengths around
  256 and 65536. The sample for long strings is the final nonzero index.
- fragmented_heap performs 24 rounds across 32 slots. The sample is
  round * 32 + slot. Blocks have distinct byte patterns. Each resize
  checks the retained prefix and every round checks all live blocks.
- heap_stress checks 24-bit size overflow, zero-size cleanup, 64 KiB
  resizing, failed realloc preservation, coalescing and recovery. It
  intentionally fills the program heap with 4 KiB blocks. The number of
  checks varies with free space. The suite needs room for at least 65539
  contiguous bytes and uses the default 448 KiB application memory map.

#### MOS file and process integration

[runtime/mos_io.h](runtime/mos_io.h) tests a host-generated 65539-byte file
across the 64 KiB boundary, SEEK_SET/CUR/END, failed seeks, ftell with
pushback and overwriting a file in update mode. Fab's directory backend
reported a stale zero size on a newly written w+b handle. The suite reads
the overwritten bytes on that handle, then reopens it to test the final
size and EOF. The FAT32 target adds fat_growth to check the file size,
SEEK_END and EOF after growth on the same open handle. Mixed line endings include
CRLF, LF, lone and trailing CR, and CR followed by CRLF. EOF tests exercise
empty files, partial elements, unterminated lines, repeated reads, clearerr,
rewind and ungetc. Only report mode runs these groups.

[runtime/moscheck.c](runtime/moscheck.c) is linked with complex argument
processing and the optional MOS exit handler. Each invocation is a fresh
process. [run.py](runtime/run.py) checks raw bytes independently of libc,
including truncation and append, quoted arguments, redirected stdin and
stdout, and freopen of all three standard streams. Use a space after '<'
when a later '>' could cause MOS to expand an angle-bracket expression.
The attached form is tested with the output redirection first. Stderr
uses freopen because the argument parser does not implement 2>.

The exit handler maps termination to MOS success so autoexec can continue
after exit(1) and abort. The tests check callback traces, not VDP messages.
M marks entry. Normal return and exit produce Z, a newly registered N,
the on_exit status and cookie C, then A twice for duplicate registrations.
Quick exit produces RQ only after M. _Exit and abort leave just M. A final
mkdir command verifies control returned to MOS. Host byte comparisons are
reported separately from the on-target check count.

#### Library tests

Other groups exercise memory overlap and bounds, string search and
tokenization, numeric parsing and overflow, integer arithmetic, seeded
randomness, sorting and searching, heap preservation, formatted I/O,
UTC calendar conversion and
setjmp/longjmp. The emulator adds binary file transfers, EOF, clearerr,
rewind, pushback and removal.

Add a static function in [runtime/main.c](runtime/main.c), register it
with RUN in main and use CHECK for each expectation. Guard dependent
operations after failures. Prefer fixed inputs with independently known
answers. Keep destructive I/O on the disposable SD card. Run both make targets before
submitting changes.

Interactive keyboard input, VDP graphics, live clock timing and physical
peripherals are outside this suite.
