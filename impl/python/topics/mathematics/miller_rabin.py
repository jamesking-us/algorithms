"""The Miller-Rabin primality test: look for a base whose powers prove that n is composite."""

from algoviz import Tracer

BASES = [2, 3, 5, 7]  # no composite below 3,215,031,751 fools all four


def power_mod(base: int, exponent: int, modulus: int) -> int:
    """base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1."""
    result = 1
    square = base % modulus
    while exponent > 0:
        if exponent % 2 == 1:
            result = result * square % modulus
        square = square * square % modulus
        exponent //= 2
    return result


def is_prime(n: int, t: Tracer) -> bool:
    """Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits."""
    if n < 2:
        t.note(f"{n} is below 2, and the primes start at 2")
        return False
    if n % 2 == 0:
        t.note("2 is the only even prime" if n == 2 else f"{n} is even: 2 divides it")
        return n == 2

    # Write n - 1 as d times a power of two, with d odd.
    d, s = n - 1, 0
    t.set("d", d)
    t.set("s", s)
    while d % 2 == 0:
        d //= 2
        s += 1
        t.set("d", d)
        t.set("s", s)
    t.note(f"{n} − 1 = {d} × {1 << s}, and {d} is odd")

    bases = [a for a in BASES if a < n]
    exponents = [str(d << r) for r in range(s)]  # d, 2d, 4d, ... up to (n - 1) / 2
    powers = t.table("powers", [str(a) for a in bases], exponents)  # powers[a][e] = a^e mod n
    witnesses = t.list("witnesses")
    for row in range(len(bases)):
        x = power_mod(bases[row], d, n)
        powers.set(row, 0, x)
        column = 0
        passed = x == 1 or x == n - 1
        while not passed and column < s - 1:
            x = x * x % n  # the next power in the row is the square of this one
            column += 1
            powers.set(row, column, x)
            passed = x == n - 1
        if passed:
            powers.mark(row, column, "done")  # a prime would do this too: the base says nothing against n
        else:
            powers.mark(row, column, "rejected")  # no prime leaves such a row: n is composite
            witnesses.append(bases[row])

    prime = witnesses.size() == 0
    t.set("prime", "yes" if prime else "no")
    if prime:
        t.note(f"No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: {n} is prime")
    else:
        t.note(f"One witness is proof enough: {n} is composite")
    return prime


def run(input: dict, t: Tracer) -> None:
    is_prime(input["n"], t)
