"""Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
at x = 0, while k - 1 shares fit every possible secret equally well."""

from algoviz import Prng, Tracer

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


def check_value(secret: int) -> int:
    """A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits."""
    h = 2166136261
    for ch in str(secret):
        h ^= ord(ch)
        h = (h * 16777619) % (1 << 32)
    return h & 0xFFFF


def hex4(value: int) -> str:
    return f"{value:04x}"


def evaluate(coefficients: list[int], x: int, p: int) -> int:
    """The polynomial's value at x, by Horner's rule, modulo p."""
    value = 0
    for c in reversed(coefficients):
        value = (value * x + c) % p
    return value


def interpolate(xs: list[int], ys: list[int], at: int, p: int, work) -> int:
    """The value at `at` of the one polynomial of degree below len(xs) through the points, by Lagrange's formula:
    the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
    With a table, each point's working is shown in its row."""
    total = 0
    for j in range(len(xs)):
        numerator = 1
        denominator = 1
        for m in range(len(xs)):
            if m != j:
                numerator = numerator * ((at - xs[m] + p) % p) % p
                denominator = denominator * ((xs[j] - xs[m] + p) % p) % p
        inv = inverse(denominator, p)
        term = ys[j] * numerator % p * inv % p
        if work is not None:
            work.set(j, NUMERATOR, numerator)
            work.set(j, DENOMINATOR, denominator)
            work.set(j, INVERSE, inv)
            work.set(j, TERM, term)
        total = (total + term) % p
    return total


def deal(secret: int, k: int, n: int, p: int, prng: Prng, t: Tracer):
    """Choose the polynomial and hand out shares 1 to n. Returns the shares table."""
    coefficients = [secret] + [prng.next_int(p) for _ in range(k - 1)]
    t.labelled_array("coefficients", coefficients, [f"a{j}" for j in range(k)])
    shares = t.table("shares", ["dealt", "received"], [f"x={x}" for x in range(1, n + 1)])
    for x in range(1, n + 1):
        shares.set(0, x - 1, evaluate(coefficients, x, p))
    return shares


def shamir(input: dict, t: Tracer) -> int:
    """Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
    or -1 if too few shares were used."""
    p = input["prime"]
    k = input["k"]
    n = input["n"]
    secret = input["secret"]
    t.set("modulus", p)
    t.note(f"The secret, {secret}, is a0, the constant term of a polynomial of degree {k - 1} whose other "
           f"coefficients are random. Share x is the polynomial's value at x, for x = 1 to {n}")
    shares = deal(secret, k, n, p, Prng(input["seed"]), t)
    check = check_value(secret)
    t.set("check value", hex4(check))
    use = input["use"]
    xs: list[int] = []
    ys: list[int] = []
    for x in use:
        y = shares.value(0, x - 1)
        for bad_x, bad_y in input["corrupt"]:
            if bad_x == x:
                y = bad_y
        shares.set(1, x - 1, y)
        if y != shares.value(0, x - 1):
            shares.mark(1, x - 1, "target")
        xs.append(x)
        ys.append(y)
    if len(use) < k:
        return guess(xs, ys, n, p, t)
    work = t.table("interpolation", [f"share x={xs[j]}" for j in range(k)],
                   ["x", "y", "numerator", "denominator", "inverse", "term"])
    t.note(f"Any {k} shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0")
    for j in range(k):
        work.set(j, X, xs[j])
        work.set(j, Y, ys[j])
    rebuilt = interpolate(xs[:k], ys[:k], 0, p, work)
    t.set("rebuilt secret", rebuilt)
    if check_value(rebuilt) == check:
        t.note(f"The rebuilt secret is {rebuilt}, and its fingerprint matches the check value {hex4(check)}")
    else:
        t.note(f"The rebuilt secret is {rebuilt}, but its fingerprint is {hex4(check_value(rebuilt))}, not the published "
               f"{hex4(check)}: some share is wrong. Interpolation alone cannot tell which")
    return rebuilt


def guess(xs: list[int], ys: list[int], n: int, p: int, t: Tracer) -> int:
    """With one share too few, try every candidate secret: each gives a different polynomial through the shares,
    so each implies a different value for a share nobody has shown. All are equally possible."""
    unseen = next(x for x in range(1, n + 1) if x not in xs)
    t.note(f"Only {len(xs)} shares. Try each possible secret s: the polynomial through (0, s) and the shares exists "
           f"for every s. Below, the value it gives share {unseen}")
    implied = t.labelled_array(f"share {unseen} for each guess", [0] * p, [str(s) for s in range(p)])
    for s in range(p):
        value = interpolate([0] + xs, [s] + ys, unseen, p, None)
        implied.set(s, value)
    t.note(f"Every guess fits, and each gives share {unseen} a different value: the {len(xs)} shares say nothing at all "
           "about the secret")
    return -1


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Corrupted")
    shamir(input, t)
