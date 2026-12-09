from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


def is_prime(n: int) -> bool:
    """Trial division: fine for the numbers these generators make."""
    if n < 2:
        return False
    d = 2
    while d * d <= n:
        if n % d == 0:
            return False
        d += 1
    return True


@generator("mathematics/pascals-triangle")
def rows_and_pattern(prng: Prng) -> dict:
    """One to sixteen rows, and one of the four patterns; a hockey stick needs a row below its last entry."""
    rows = between(prng, 1, 16)
    show = ["row-sums", "hockey-stick", "diagonals", "odd"][prng.next_int(4)]
    if show != "hockey-stick":
        return {"rows": rows, "show": show}
    rows = max(rows, 2)
    column = prng.next_int(rows - 1)
    last = between(prng, column, rows - 2)
    return {"rows": rows, "show": show, "column": column, "last": last}


@generator("mathematics/euler-totient")
def number_and_limit(prng: Prng) -> dict:
    """A number to factorise, from 1 up to 2^31 - 1, often a prime power or a product of small primes; a sieve up to 80."""
    choice = prng.next_int(5)
    if choice == 0:
        number = 1 + prng.next_int(100)
    elif choice == 1:
        number = between(prng, 2, 13) ** between(prng, 1, 8)
    elif choice == 2:
        number = 1
        for _ in range(between(prng, 1, 8)):
            prime = [2, 3, 5, 7, 11, 13, 17, 19, 23][prng.next_int(9)]
            if number * prime < 2**31:
                number *= prime
    elif choice == 3:
        number = [2147483647, 2147483646, 1000000007, 999999937, 46337 * 46327, 65536][prng.next_int(6)]
    else:
        number = 1 + prng.next_int(2**31 - 1)
    return {"number": number, "n": 1 + prng.next_int(80)}


@generator("mathematics/segmented-sieve")
def range_and_block(prng: Prng) -> dict:
    """A range of up to 150 numbers below 3000, sometimes starting at 0 or ending on a perfect square."""
    high = prng.next_int(3000)
    if prng.next_int(4) == 0:
        root = prng.next_int(55)
        high = root * root
    low = max(0, high - prng.next_int(150))
    if prng.next_int(5) == 0:
        low = 0 if high < 150 else low
    return {"low": low, "high": high, "block": between(prng, 1, 30)}


@generator("mathematics/chinese-remainder-theorem")
def congruences(prng: Prng) -> dict:
    """One to four congruences with moduli up to 60, which often share factors; or two with moduli up to 40000."""
    if prng.next_int(4) == 0:
        moduli = [between(prng, 1, 40000) for _ in range(2)]
    else:
        moduli = [between(prng, 1, 60) for _ in range(between(prng, 1, 4))]
    if prng.next_int(2) == 0:
        x = prng.next_int(1_000_000)  # a common solution exists
        pairs = [[x % m, m] for m in moduli]
    else:
        pairs = [[prng.next_int(m), m] for m in moduli]
    return {"congruences": pairs}


@generator("mathematics/pollard-rho")
def odd_composite(prng: Prng) -> dict:
    """An odd composite below 2^31: a product of two odd numbers, a prime power, or a product of two primes near each other."""
    choice = prng.next_int(4)
    if choice == 0:
        prime = [3, 5, 7, 11, 13, 17, 19, 23, 29, 31][prng.next_int(10)]
        power = between(prng, 2, 6)
        n = prime**power
    elif choice == 1:
        a = 2 * between(prng, 1, 1000) + 1
        b = 2 * between(prng, 1, 1000) + 1
        n = a * b
    elif choice == 2:
        a = 2 * between(prng, 1, 20000) + 1
        largest = (2**31 - 1) // a  # so that a·b stays below 2^31
        b = 2 * between(prng, 1, (largest - 1) // 2) + 1
        n = a * b
    else:
        a = 2 * between(prng, 1, 200) + 1
        b = a + 2 * between(prng, 1, 10)
        n = a * b
    return {"n": n, "start": prng.next_int(min(n, 10))}


@generator("mathematics/matrix-exponentiation")
def index_and_modulus(prng: Prng) -> dict:
    """F(n) for n up to 45 with no modulus, or n up to a million with a modulus up to 2^31 - 1."""
    if prng.next_int(2) == 0:
        return {"n": prng.next_int(46)}
    modulus = [between(prng, 1, 20), between(prng, 1, 2**31 - 1)][prng.next_int(2)]
    return {"n": prng.next_int(1_000_001), "modulus": modulus}


@generator("mathematics/diffie-hellman")
def key_exchange(prng: Prng) -> dict:
    """A prime below 60 with the eavesdropper, or one below 2^31 without; any g from 2 to p - 1; secrets from 1 to p - 2."""
    small = prng.next_int(2) == 0
    p = between(prng, 5, 59) if small else between(prng, 5, 2**31 - 1)
    while not is_prime(p):
        p -= 1
    p = max(p, 5)
    found = {"p": p, "g": between(prng, 2, p - 1), "a": between(prng, 1, p - 2), "b": between(prng, 1, p - 2)}
    if small:
        found["eavesdrop"] = True
    return found


@generator("mathematics/big-integer-arithmetic")
def two_numbers(prng: Prng) -> dict:
    """Two numbers of up to 16 digits to add or up to 8 to multiply; now and then a zero, or nothing but nines."""
    operation = ["add", "multiply"][prng.next_int(2)]
    longest = 16 if operation == "add" else 8

    def number() -> str:
        length = between(prng, 1, longest)
        choice = prng.next_int(6)
        if choice == 0:
            return "0"
        if choice == 1:
            return "9" * length
        return str(between(prng, 1, 9)) + "".join(str(prng.next_int(10)) for _ in range(length - 1))

    return {"operation": operation, "x": number(), "y": number()}
