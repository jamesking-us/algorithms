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
