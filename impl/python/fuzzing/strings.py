from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


def text_and_pattern(prng: Prng) -> dict:
    """A text over a small alphabet, and a pattern that is usually cut from it so that matches occur."""
    alphabet = ["AB", "ABC", "ACGT", "AB C"][prng.next_int(4)]
    text = random_string(prng, alphabet, prng.next_int(25))
    m = 1 + prng.next_int(5)
    if text and prng.next_int(3) > 0:
        start = prng.next_int(len(text))
        pattern = text[start : start + m]
    else:
        pattern = random_string(prng, alphabet, m)
    return {"text": text, "pattern": pattern}


@generator("strings/naive-pattern-matching")
def naive_pattern_matching(prng: Prng) -> dict:
    return text_and_pattern(prng)


@generator("strings/knuth-morris-pratt", "strings/rabin-karp", "strings/boyer-moore-horspool")
def pattern_search(prng: Prng) -> dict:
    return text_and_pattern(prng)


@generator("strings/z-algorithm")
def z_algorithm(prng: Prng) -> dict:
    """Half the time a search, half the time a string for its Z array alone."""
    if prng.next_int(2) == 0:
        return text_and_pattern(prng)
    alphabet = ["A", "AB", "ABC"][prng.next_int(3)]
    return {"text": random_string(prng, alphabet, prng.next_int(20))}


@generator("strings/manacher")
def manacher(prng: Prng) -> dict:
    alphabet = ["A", "AB", "ABC"][prng.next_int(3)]
    return {"text": random_string(prng, alphabet, prng.next_int(15))}


@generator("strings/lz77-compression")
def lz77_compression(prng: Prng) -> dict:
    """Small alphabets, so that repeats are common, and texts longer than the window."""
    alphabet = ["A", "AB", "ABC", "ABCD"][prng.next_int(4)]
    return {"text": random_string(prng, alphabet, prng.next_int(25))}
