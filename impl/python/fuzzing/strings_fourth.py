"""Generators for the fourth group of string topics: Boyer-Moore and the compression transforms and coders."""

from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


def runs(prng: Prng, alphabet: str, count: int, longest: int) -> str:
    """A string made of `count` runs of random characters, each 1 to `longest` long."""
    return "".join(alphabet[prng.next_int(len(alphabet))] * (1 + prng.next_int(longest)) for _ in range(count))


@generator("strings/boyer-moore")
def text_and_pattern(prng: Prng) -> dict:
    """A short text over a small alphabet and a pattern of 1 to 6 characters, often cut from the text."""
    alphabet = ["ab", "abc", "ACGT", "ab "][prng.next_int(4)]
    text = random_string(prng, alphabet, prng.next_int(25))
    m = 1 + prng.next_int(6)
    if text and prng.next_int(2) == 0:
        start = prng.next_int(len(text))
        pattern = text[start : start + m]
    else:
        pattern = random_string(prng, alphabet, m)
    return {"text": text, "pattern": pattern}


@generator("strings/run-length-encoding")
def text_with_runs(prng: Prng) -> dict:
    """Runs of letters, some longer than nine so that counts have two digits, or no runs at all."""
    if prng.next_int(4) == 0:
        return {"text": random_string(prng, "ABCDEFGH", prng.next_int(10))}
    return {"text": runs(prng, ["AB", "ABC", "W B"][prng.next_int(3)], prng.next_int(6), [3, 14][prng.next_int(2)])}


@generator("strings/move-to-front")
def text_for_move_to_front(prng: Prng) -> dict:
    """A non-empty text, sometimes made of runs, as the output of the Burrows-Wheeler transform tends to be."""
    alphabet = ["ab", "abc$", "abcde"][prng.next_int(3)]
    if prng.next_int(2) == 0:
        return {"text": runs(prng, alphabet, 1 + prng.next_int(5), 4)}
    return {"text": random_string(prng, alphabet, 1 + prng.next_int(14))}


@generator("strings/lzw-compression")
def text_for_lzw(prng: Prng) -> dict:
    """A non-empty text over two to four letters, so that phrases repeat and codes arrive before they are known."""
    alphabet = ["A", "AB", "ABC", "TOBE"][prng.next_int(4)]
    return {"text": random_string(prng, alphabet, 1 + prng.next_int(20))}


@generator("strings/burrows-wheeler-transform")
def text_for_bwt(prng: Prng) -> dict:
    """A non-empty lowercase text of up to ten characters, often periodic."""
    alphabet = ["a", "ab", "abc", "ainps"][prng.next_int(4)]
    if prng.next_int(3) == 0:
        unit = random_string(prng, alphabet, 1 + prng.next_int(3))
        return {"text": (unit * 10)[: 1 + prng.next_int(10)]}
    return {"text": random_string(prng, alphabet, 1 + prng.next_int(10))}


@generator("strings/arithmetic-coding")
def model_and_message(prng: Prng) -> dict:
    """A model of two to four symbols and an end marker with counts totalling at most 16, and a message for it."""
    symbols = ["A!", "AB!", "ABC!", "ABCD!"][prng.next_int(4)]
    counts = [1 + prng.next_int(4) for _ in symbols]
    body = random_string(prng, symbols[:-1], prng.next_int(9))
    return {"symbols": symbols, "counts": counts, "message": body + symbols[-1]}
