"""Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high."""

from algoviz import Tracer


def integer_square_root(n: int) -> int:
    """The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error."""
    if n < 2:
        return n
    x = n
    y = (x + 1) // 2
    while y < x:  # each step comes down towards √n and stops at the first estimate that does not decrease
        x = y
        y = (x + n // x) // 2
    return x


def number_table(first: int, last: int, width: int) -> dict:
    """The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank."""
    numbers = [k if k >= 2 else None for k in range(first, last + 1)]
    numbers += [None] * (-len(numbers) % width)
    return {"values": [numbers[k : k + width] for k in range(0, len(numbers), width)]}


def base_primes(limit: int, t: Tracer) -> list[int]:
    """The primes up to limit, by the ordinary sieve of Eratosthenes."""
    shown = max(limit, 1)  # the table has at least one cell, for 1
    base = t.grid("base", number_table(1, shown, min(shown, 10)))
    crossed_out = [False] * (limit + 1)
    primes = []
    for p in range(2, limit + 1):
        if crossed_out[p]:
            continue
        primes.append(p)
        base.mark_cell(p - 1, "done")
        for multiple in range(p * p, limit + 1, p):
            crossed_out[multiple] = True
            base.mark_cell(multiple - 1, "rejected")
    return primes


def segmented_sieve(low: int, high: int, block: int, t: Tracer) -> list[int]:
    """Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31."""
    limit = integer_square_root(high)  # a composite up to high has a prime factor no larger than this
    t.set("√high", limit)
    primes = base_primes(limit, t)
    segments = t.grid("segments", number_table(low, high, block))
    found = []
    for lo in range(low, high + 1, block):
        hi = min(lo + block - 1, high)
        t.enter("segment", lo=lo, hi=hi)
        crossed_out = [False] * (hi - lo + 1)  # memory for one block only
        for p in primes:
            if p * p > hi:
                break  # this prime, and every later one, has no composite multiple to cross out here
            first = max(p * p, (lo + p - 1) // p * p)  # the first multiple of p in the block, but never p itself
            t.set("p", p)
            t.set("first multiple", first)
            for multiple in range(first, hi + 1, p):
                crossed_out[multiple - lo] = True
                segments.mark_cell(multiple - low, "rejected")
        for k in range(lo, hi + 1):
            if k >= 2 and not crossed_out[k - lo]:
                found.append(k)
                segments.mark_cell(k - low, "done")
        t.set("p", None)
        t.set("first multiple", None)
        t.exit()
    t.note(f"{len(found)} primes from {low} to {high}, using {len(primes)} base primes and {block} flags at a time")
    return found


def run(input: dict, t: Tracer) -> None:
    segmented_sieve(input["low"], input["high"], input["block"], t)
