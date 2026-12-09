"""Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once."""

from algoviz import TracedGrid, Tracer

PRIME, POWER, PHI = range(3)  # the columns of the factor table
WIDTH = 10  # numbers per row of the sieve table, so that k sits in row k // 10, column k % 10


def count_prime_factors(n: int) -> int:
    """How many different primes divide n, so that the factor table has a row for each."""
    count = 0
    p = 2
    while p * p <= n:
        if n % p == 0:
            count += 1
            while n % p == 0:
                n //= p
        p += 1
    return count + (1 if n > 1 else 0)


def totient(n: int, t: Tracer) -> int:
    """Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.

    n must be from 1 to 2^31 - 1."""
    rows = count_prime_factors(n)
    table = t.table("factors of " + str(n), ["start"] + [str(i + 1) for i in range(rows)], ["p", "power", "φ"])
    phi = n  # start from all n numbers, then strike out the multiples of each prime factor in turn
    table.set(0, PHI, phi)
    row = 0
    rest = n  # what is left of n once the primes found so far are divided out
    p = 2
    while p * p <= rest:  # a composite rest has a prime factor no larger than its square root
        if rest % p == 0:
            power = 0
            while rest % p == 0:
                rest //= p
                power += 1
            phi = phi // p * (p - 1)  # one number in every p is a multiple of p: keep the other p - 1
            row += 1
            table.set(row, PRIME, p)
            table.set(row, POWER, power)
            table.set(row, PHI, phi)
        p += 1
    if rest > 1:  # what is left has no factor up to its square root: it is a prime
        phi = phi // rest * (rest - 1)
        row += 1
        table.set(row, PRIME, rest)
        table.set(row, POWER, 1)
        table.set(row, PHI, phi)
    table.mark(row, PHI, "path")
    t.note(f"φ({n}) = {phi}: that many numbers from 1 to {n} share no factor with it")
    return phi


def sieve_table(n: int) -> dict:
    """The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank."""
    numbers = [k if k >= 1 else None for k in range(n + 1)]
    numbers += [None] * (-len(numbers) % WIDTH)
    return {
        "values": [numbers[k : k + WIDTH] for k in range(0, len(numbers), WIDTH)],
        "row_labels": [str(k) for k in range(0, len(numbers), WIDTH)],
        "col_labels": ["+" + str(c) for c in range(WIDTH)],
    }


def totient_sieve(phi: TracedGrid, n: int, t: Tracer) -> None:
    """Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p)."""
    for p in range(2, n + 1):
        if phi.get(phi.row(p), phi.col(p)) != p:
            continue  # a smaller prime has already changed it, so p is not prime
        t.set("p", p)
        phi.mark_cell(p, "done")  # untouched by every smaller prime: p is prime
        for multiple in range(p, n + 1, p):
            value = phi.get(phi.row(multiple), phi.col(multiple))
            phi.set_cell(multiple, value // p * (p - 1))  # exact: only smaller primes have divided it, so p still does
    t.set("p", None)


def run(input: dict, t: Tracer) -> None:
    number = input["number"]
    totient(number, t)
    n = input["n"]
    phi = t.grid("phi", sieve_table(n))
    t.note(f"Now every number up to {n} at once: phi[k] starts at k, found at row label + column label")
    totient_sieve(phi, n, t)
    if number <= n:
        phi.mark_cell(number, "target")
        value = phi.get(phi.row(number), phi.col(number))
        t.note(f"The sieve agrees: phi[{number}] = {value}")
