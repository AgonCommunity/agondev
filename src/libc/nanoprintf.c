// Upstream charlesnicholson/nanoprintf at 4e785aec7a1064344a70213e1f95ff0c1ac1e3be.
// Keep Agon configuration here so the vendor header can be replaced directly.
#define NANOPRINTF_USE_FLOAT_HEX_FORMAT_SPECIFIER 1
#define NANOPRINTF_USE_FLOAT_SCI_FORMAT_SPECIFIER 1
#define NANOPRINTF_USE_FLOAT_SHORTEST_FORMAT_SPECIFIER 1
#define NANOPRINTF_CONVERSION_BUFFER_SIZE 352
#define NANOPRINTF_CONVERSION_FLOAT_TYPE uint64_t
#define NANOPRINTF_IMPLEMENTATION
#include "nanoprintf.h"
