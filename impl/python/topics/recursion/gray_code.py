"""Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing."""

from algoviz import TracedGrid, Tracer


def reflect_and_prefix(codes: TracedGrid, t: Tracer, bits: int) -> None:
    """Fill the first 2^bits rows of the last `bits` columns with the Gray code of that many bits.

    The code for `bits` is the code for `bits - 1` with a 0 in front, followed by the same code
    in reverse order with a 1 in front.
    """
    t.enter("gray", bits=bits)
    if bits > 0:
        reflect_and_prefix(codes, t, bits - 1)
        n = codes.cols() - 2  # the last two columns hold numbers, not bits
        half = 1 << (bits - 1)
        low = n - bits + 1  # the columns already filled, low..n-1
        for r in range(half, 2 * half):
            # Reflect: row r is a copy of the row the same distance above the middle line.
            mirror = 2 * half - 1 - r
            for c in range(low, n):
                bit = codes.get(mirror, c)
                codes.set(r, c, bit)
        for r in range(2 * half):
            codes.set(r, n - bits, 0 if r < half else 1)  # prefix: 0 on the old half, 1 on the mirror
    t.exit()


def check_with_formula(codes: TracedGrid) -> None:
    """Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed."""
    n = codes.cols() - 2
    previous = 0  # the code in the row above
    for i in range(codes.rows()):
        value = 0
        for c in range(n):
            bit = codes.get(i, c)
            value = 2 * value + bit
        codes.set(i, n, value)
        codes.set(i, n + 1, i ^ (i >> 1))
        if i > 0:
            changed = value ^ previous  # a single bit: the one that differs from the row above
            column = n - 1
            while changed > 1:
                changed >>= 1
                column -= 1
            codes.mark(i, column, "path")
        previous = value


def run(input: dict, t: Tracer) -> None:
    n = input["bits"]
    rows = [str(i) for i in range(1 << n)]
    cols = [f"b{n - 1 - c}" for c in range(n)] + ["code", "xor"]  # the code read as a number, and i XOR (i >> 1)
    codes = t.table("codes", rows, cols)
    t.legend("path", "The bit that changed")
    reflect_and_prefix(codes, t, n)
    check_with_formula(codes)
