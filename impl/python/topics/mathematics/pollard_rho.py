"""Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n."""

from algoviz import Tracer

X, Y, GAP, GCD, X_MOD, Y_MOD = range(6)  # the columns of each attempt's table
MOST_ATTEMPTS = 20


def gcd(a: int, b: int) -> int:
    while b != 0:
        a, b = b, a % b
    return a


def step(x: int, c: int, n: int) -> int:
    """The next number in the sequence. n is below 2^31, so x·x is below 2^62."""
    return (x * x + c) % n


def count_steps(n: int, c: int, start: int) -> int:
    """How many steps the attempt with this c takes, so that its table has a row for each."""
    x = y = start
    d = 1
    steps = 0
    while d == 1:
        x = step(x, c, n)
        y = step(step(y, c, n), c, n)
        d = gcd(abs(x - y), n)
        steps += 1
    return steps


def attempt(n: int, c: int, start: int, t: Tracer) -> int:
    """Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails."""
    rows = count_steps(n, c, start) + 1
    table = t.table(f"c = {c}", [str(i) for i in range(rows)], ["x", "y", "|x − y|", "gcd", "x mod p", "y mod p"])
    x = y = start  # the tortoise x moves one step at a time, the hare y two
    table.set(0, X, x)
    table.set(0, Y, y)
    d = 1
    i = 0
    while d == 1:
        x = step(x, c, n)
        y = step(step(y, c, n), c, n)
        i += 1
        table.set(i, X, x)
        table.set(i, Y, y)
        gap = abs(x - y)
        table.set(i, GAP, gap)
        # Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
        # have met modulo p, p divides their gap, and the greatest common divisor gives it away.
        d = gcd(gap, n)
        table.set(i, GCD, d)
    if d == n:
        table.mark(i, GCD, "rejected")
        t.note(f"x and y met modulo n itself, so the gcd is {n}: no factor this time. Try again with c = {c + 1}")
        return d
    table.mark(i, GCD, "path")
    t.note(f"{d} divides {n}. Modulo {d}, the two sequences had already met while x and y were still different")
    for row in range(rows):
        table.set(row, X_MOD, table.value(row, X) % d)
        table.set(row, Y_MOD, table.value(row, Y) % d)
    table.mark(i, X_MOD, "path")
    table.mark(i, Y_MOD, "path")
    return d


def pollard_rho(n: int, start: int, t: Tracer) -> int:
    """Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31."""
    for c in range(1, MOST_ATTEMPTS + 1):
        t.set("c", c)
        d = attempt(n, c, start, t)
        if d != n:
            t.note(f"{n} = {d} × {n // d}")
            return d
    return n


def run(input: dict, t: Tracer) -> None:
    pollard_rho(input["n"], input["start"], t)
