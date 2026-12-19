"""Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse."""

from algoviz import Tracer

SENT, RECEIVED, DECODED = range(3)  # rows of the symbols table
X, Y, NUMERATOR, DENOMINATOR, INVERSE, TERM = range(6)  # columns of the interpolation table


def inverse(a: int, p: int) -> int:
    """The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p."""
    r_old, r = a, p
    s_old, s = 1, 0  # r_old = s_old * a (mod p) and r = s * a (mod p) throughout
    while r != 0:
        q = r_old // r
        r_old, r = r, r_old - q * r
        s_old, s = s, s_old - q * s
    return (s_old % p + p) % p


class ReedSolomon:
    """One block of n symbols modulo p, of which the first k are the data."""

    def __init__(self, p: int, k: int, n: int, t: Tracer) -> None:
        self.p = p
        self.k = k
        self.n = n
        self.t = t
        self.symbols = t.table("symbols", ["sent", "received", "decoded"], [f"x={x}" for x in range(n)])
        self.work = t.table("interpolation", [f"point {j + 1}" for j in range(k)],
                            ["x", "y", "numerator", "denominator", "inverse", "term"])
        self.xs: list[int] = []  # the k points the polynomial is being drawn through
        self.ys: list[int] = []

    def use_points(self, row: int, xs: list[int]) -> None:
        """Take the symbols of `row` at the k positions `xs` as the points that fix the polynomial."""
        self.xs = xs
        self.ys = []
        for j, x in enumerate(xs):
            y = self.symbols.get(row, x)
            self.ys.append(y)
            self.work.set(j, X, x)
            self.work.set(j, Y, y)

    def evaluate(self, x: int) -> int:
        """The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
        the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m."""
        p = self.p
        total = 0
        for j in range(self.k):
            numerator = 1
            denominator = 1
            for m in range(self.k):
                if m != j:
                    numerator = numerator * ((x - self.xs[m] + p) % p) % p
                    denominator = denominator * ((self.xs[j] - self.xs[m] + p) % p) % p
            inv = inverse(denominator, p)
            term = self.ys[j] * numerator % p * inv % p
            self.work.set(j, NUMERATOR, numerator)
            self.work.set(j, DENOMINATOR, denominator)
            self.work.set(j, INVERSE, inv)
            self.work.set(j, TERM, term)
            total = (total + term) % p
        return total

    def encode(self, data: list[int]) -> list[int]:
        """The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1."""
        for x in range(self.k):
            self.symbols.set(SENT, x, data[x])
        self.use_points(SENT, list(range(self.k)))
        for x in range(self.k, self.n):
            value = self.evaluate(x)
            self.symbols.set(SENT, x, value)
        return [self.symbols.value(SENT, x) for x in range(self.n)]

    def transmit(self, erased: list[int], corrupted: list[list[int]]) -> None:
        """Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced."""
        for x in range(self.n):
            if x in erased:
                self.symbols.set_text(RECEIVED, x, "?")
                self.symbols.mark(RECEIVED, x, "frontier")
            else:
                self.symbols.set(RECEIVED, x, self.symbols.value(SENT, x))
        for x, value in corrupted:
            self.symbols.set(RECEIVED, x, value)
            self.symbols.mark(RECEIVED, x, "target")

    def decode(self, erased: list[int]) -> tuple[str, list[int]]:
        """Rebuild the data from the symbols that arrived. Returns "ok", "too few" or "inconsistent", and the data
        (empty when too few symbols arrived; not to be trusted when the symbols are inconsistent)."""
        survivors = [x for x in range(self.n) if x not in erased]
        if len(survivors) < self.k:
            self.t.note(f"Only {len(survivors)} symbols arrived, and {self.k} are needed. Through {len(survivors)} points "
                        f"there are many polynomials of degree below {self.k}: the data cannot be recovered")
            return "too few", []
        used = survivors[:self.k]
        spare = survivors[self.k:]
        self.use_points(RECEIVED, used)
        for x in range(self.k):
            if x in used:
                self.symbols.set(DECODED, x, self.ys[used.index(x)])
            else:
                value = self.evaluate(x)
                self.symbols.set(DECODED, x, value)
                self.symbols.mark(DECODED, x, "done")
        # Every further symbol that arrived must lie on the same polynomial.
        consistent = True
        for x in spare:
            value = self.evaluate(x)
            self.symbols.set(DECODED, x, value)
            if value == self.symbols.get(RECEIVED, x):
                self.symbols.mark(DECODED, x, "visited")
            else:
                self.symbols.mark(DECODED, x, "path")
                consistent = False
        data = [self.symbols.value(DECODED, x) for x in range(self.k)]
        if not consistent:
            self.t.note(f"The symbols that arrived do not lie on one polynomial of degree below {self.k}: at least one is "
                        "wrong. Finding which one takes more machinery than interpolation")
            return "inconsistent", data
        return "ok", data


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Erased")
    t.legend("target", "Corrupted in transit")
    t.legend("done", "Recovered")
    t.legend("visited", "Spare symbol agrees")
    t.legend("path", "Spare symbol disagrees")
    data = input["data"]
    erased = input["erased"]
    code = ReedSolomon(input["prime"], len(data), input["n"], t)
    t.set("modulus", input["prime"])
    t.note(f"The {len(data)} data symbols are the polynomial's values at x = 0 to {len(data) - 1}. "
           f"Interpolate to get its values at x = {len(data)} to {input['n'] - 1}")
    code.encode(data)
    code.transmit(erased, input["corrupted"])
    if len(erased) <= input["n"] - len(data):
        t.note(f"Draw the polynomial through the first {len(data)} symbols that arrived, and read off the rest")
    status, decoded = code.decode(erased)
    if status == "ok":
        if decoded != data:
            t.note("Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice")
        elif len(erased) == input["n"] - len(data):
            t.note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed")
        else:
            t.note("The data is recovered, and every spare symbol agrees with the polynomial")
