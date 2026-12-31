"""Generate exact-width LLVM operations and independent little-endian test vectors."""
from pathlib import Path
import struct
import sys

WIDTHS = (8, 16, 24, 32, 48, 64)


def signed(x, n):
    return x - (1 << n) if x >> (n - 1) else x


def encode(x, n):
    return list((x % (1 << n)).to_bytes(n // 8, "little"))


def cases(n):
    top = 1 << (n - 1)
    mask = 2 * top - 1
    pattern = 0xD391A7502EC486B2 & mask
    pairs = [(0, 1), (1, mask), (mask, 1), (mask, mask), (top, 1),
             (top, 3), (top + 1, mask - 2), (top - 1, 7), (123, mask - 4),
             (pattern, 13), (pattern, top + 5), (mask, top - 1)]
    for boundary in WIDTHS:
        if boundary < n:
            pairs.append((mask - 1, (1 << boundary) + 1))
    for a, b in pairs:
        x, y = signed(a, n), signed(b, n)
        assert b and (x, y) != (-top, -1)
        q = abs(x) // abs(y) * (-1 if (x < 0) != (y < 0) else 1)
        # LLVM mul returns the low n bits for both signed and unsigned inputs.
        for op, value in (("mul", a*b), ("udiv", a//b), ("urem", a%b),
                          ("sdiv", q), ("srem", x-q*y), ("and", a & b),
                          ("or", a | b), ("xor", a ^ b)):
            yield op, a, b, value, n
    for a in (pattern, top - 1):
        for k in range(n):
            yield "shl", a, k, a << k, n
            yield "lshr", a, k, a >> k, n
            yield "ashr", a, k, signed(a, n) >> k, n
    for a in (0, mask, pattern, top - 1, 0x50, *(1 << k for k in range(n))):
        yield "not", a, None, ~a, n
        yield "ctpop", a, None, bin(a).count("1"), n
        yield "ctlz", a, None, n - a.bit_length(), n
        yield "cttz", a, None, (a & -a).bit_length()-1 if a else n, n
        yield "bitreverse", a, None, int(format(a, f"0{n}b")[::-1], 2), n
        if n % 16 == 0:
            yield "bswap", a, None, int.from_bytes(bytes(encode(a, n)), "big"), n
    for a in (0, 1, top, mask, pattern, top - 1, top >> 1, 0x50):
        for m in WIDTHS:
            if m < n:
                yield "trunc", a, None, a, m
            elif m > n:
                yield "sext", a, None, signed(a, n), m
                yield "zext", a, None, a, m


def floating_cases(n):
    # Powers of two and small values are exact in both IEEE formats.
    top = 1 << (n - 1)
    for m, fmt in ((32, "<f"), (64, "<d")):
        def bits(value):
            return int.from_bytes(struct.pack(fmt, value), "little")

        for a in (0, 1, 93, top, top + top//2, 2*top - 1):
            yield "sitofp", a, None, bits(signed(a, n)), m
            yield "uitofp", a, None, bits(a), m
        for value in (0, 1.75, -1.75, -top, top//2):
            yield "fptosi", bits(value), None, int(value), m
        for value in (0, 1.75, 93.5, top, top + top//2):
            yield "fptoui", bits(value), None, int(value), m


def operation(op, n, m, binary):
    if binary:
        return f"{op} i{n} %a, %b"
    if n != m:
        return f"{op} i{n} %a to i{m}"
    if op == "not":
        return f"xor i{n} %a, -1"
    # false defines the count for a zero operand as the full width.
    flag = op in ("ctlz", "cttz")
    name = f"@llvm.{op}.i{n}"
    print(f"declare i{n} {name}(i{n}{', i1' if flag else ''})", file=ir)
    return f"call i{n} {name}(i{n} %a{', i1 false' if flag else ''})"


def generate(n):
    groups = {}
    for op, a, b, expected, m in cases(n):
        row = encode(a, n) + ([] if b is None else encode(b, n)) + encode(expected, m)
        groups.setdefault((op, m, b is not None), []).append(row)
    for op, a, b, expected, m in floating_cases(n):
        src, dst = (m, n) if op.startswith("fp") else (n, m)
        row = encode(a, src) + encode(expected, dst)
        groups.setdefault((op, m, False), []).append(row)
    for (op, m, binary), rows in groups.items():
        name = f"test_{op}_{n}" + (f"_to_{m}" if n != m else "")
        src, dst, size = f"i{n}", f"i{m}", m // 8
        if "fp" in op:
            fp = "float" if m == 32 else "double"
            if op.startswith("fp"):
                src, dst, size = fp, f"i{n}", n // 8
            else:
                dst = fp
            name = f"test_{op}_{src}_to_{dst}"
            expr = f"{op} {src} %a to {dst}"
        else:
            expr = operation(op, n, m, binary)
        print(f"define void @{name}(ptr %input, ptr %output) {{", file=ir)
        print(f"  %a = load {src}, ptr %input, align 1", file=ir)
        if binary:
            print(f"  %rhs = getelementptr i8, ptr %input, i24 {n//8}", file=ir)
            print(f"  %b = load i{n}, ptr %rhs, align 1", file=ir)
        print(f"  %r = {expr}\n  store {dst} %r, ptr %output, align 1\n  ret void\n}}", file=ir)
        assert len(rows) <= 255 and size <= 8
        print(f"extern void {name}(const unsigned char *, unsigned char *);", file=c)
        print(f"static const unsigned char {name}_data[] = {{", file=c)
        for row in rows:
            print("    " + ", ".join(map(str, row)) + ",", file=c)
        print("};", file=c)
        entries.append(f'    {{"{name}", {name}, {name}_data, {len(rows)}, {len(rows[0])}, {size}}},')


if __name__ == "__main__":
    out = Path(sys.argv[1])
    entries = []
    with (out / "integer.ll").open("w") as ir, (out / "integer.h").open("w") as c:
        for width in WIDTHS:
            generate(width)
        print("static const struct operation operations[] = {", *entries, "};", sep="\n", file=c)
