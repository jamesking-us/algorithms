"""Generators for the third group of string topics and the number-theory topics built with them."""

from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


@generator("strings/aho-corasick")
def patterns_and_text(prng: Prng) -> dict:
    """A few distinct short patterns over a small alphabet, so that they share prefixes and suffixes."""
    alphabet = ["ab", "abc", "abcd"][prng.next_int(3)]
    patterns: list[str] = []
    for _ in range(1 + prng.next_int(5)):
        pattern = random_string(prng, alphabet, 1 + prng.next_int(4))
        if pattern not in patterns:
            patterns.append(pattern)
    return {"patterns": patterns, "text": random_string(prng, alphabet, prng.next_int(20))}


@generator("strings/suffix-array")
def text_and_maybe_pattern(prng: Prng) -> dict:
    """A non-empty text over a small alphabet, so that suffixes share long prefixes; half the time a pattern to find."""
    alphabet = ["a", "ab", "abc", "ab$ "][prng.next_int(4)]
    text = random_string(prng, alphabet, 1 + prng.next_int(14))
    if prng.next_int(2) == 0:
        return {"text": text}
    m = 1 + prng.next_int(4)
    if prng.next_int(3) > 0:
        start = prng.next_int(len(text))
        return {"text": text, "pattern": text[start : start + m]}
    return {"text": text, "pattern": random_string(prng, alphabet, m)}


def random_regex(prng: Prng, alphabet: str, depth: int) -> str:
    """An expression from the grammar the topic parses: at most one repetition operator after each atom."""
    branches = []
    for _ in range(1 + (prng.next_int(4) == 0)):
        pieces = []
        for _ in range(1 + prng.next_int(3)):
            if depth > 0 and prng.next_int(4) == 0:
                atom = "(" + random_regex(prng, alphabet, depth - 1) + ")"
            else:
                atom = alphabet[prng.next_int(len(alphabet))]
            pieces.append(atom + ["", "", "", "*", "+", "?"][prng.next_int(6)])
        branches.append("".join(pieces))
    return "|".join(branches)


@generator("strings/thompson-nfa")
def regex_and_text(prng: Prng) -> dict:
    """A small expression over two or three letters and a short text, often one the expression nearly matches."""
    alphabet = ["ab", "abc"][prng.next_int(2)]
    return {"regex": random_regex(prng, alphabet, 2), "text": random_string(prng, alphabet, prng.next_int(8))}


@generator("mathematics/fast-fourier-transform")
def polynomials_numbers_or_values(prng: Prng) -> dict:
    """Two polynomials of up to 8 terms, two numbers of up to 8 digits, or 1 to 16 values to transform.

    Coefficients are small or up to 100 in size, and may be negative."""
    choice = prng.next_int(3)
    if choice == 0:
        return {"x": prng.next_int(100_000_000), "y": prng.next_int(100_000_000)}
    limit = [3, 9, 100][prng.next_int(3)]
    if choice == 1:
        n = 1 << prng.next_int(5)
        return {"values": [prng.next_int(2 * limit + 1) - limit for _ in range(n)]}
    a = [prng.next_int(2 * limit + 1) - limit for _ in range(1 + prng.next_int(8))]
    b = [prng.next_int(2 * limit + 1) - limit for _ in range(1 + prng.next_int(8))]
    return {"a": a, "b": b}


def next_prime(n: int) -> int:
    """The smallest prime at least n, found by trial division."""
    while n < 2 or any(n % k == 0 for k in range(2, int(n**0.5) + 1)):
        n += 1
    return n


@generator("mathematics/rsa")
def key_and_message(prng: Prng) -> dict:
    """Two different odd primes with a product below 2^31, a public exponent, and a number to encrypt or sign.

    The primes are small, medium or as large as fits, and the exponent often shares a factor with φ."""
    limit = [40, 2000, 46000][prng.next_int(3)]
    p = next_prime(3 + prng.next_int(limit))
    q = next_prime(3 + prng.next_int(limit))
    while q == p:
        q = next_prime(q + 1)
    phi = (p - 1) * (q - 1)
    e = [3, 5, 17, 65537][prng.next_int(4)]
    if e >= phi:
        e = 3
    value = prng.next_int(p * q)
    if prng.next_int(2) == 0:
        return {"p": p, "q": q, "e": e, "message": value}
    return {"p": p, "q": q, "e": e, "digest": value}
