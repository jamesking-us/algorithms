from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


def letters(prng: Prng, alphabet: str, low: int, high: int) -> str:
    """A string of low to high characters drawn from the alphabet."""
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(between(prng, low, high)))


@generator("dynamic-programming/longest-palindromic-subsequence", "dynamic-programming/palindrome-partitioning")
def short_text(prng: Prng) -> dict:
    """One to ten characters; a small alphabet makes palindromes common, a large one rare."""
    alphabet = ["AB", "ABC", "ABCDEFGH"][prng.next_int(3)]
    return {"text": letters(prng, alphabet, 1, 10)}


@generator("dynamic-programming/longest-common-substring")
def two_texts(prng: Prng) -> dict:
    """Two strings of up to nine characters, sometimes empty, over a small or a larger alphabet."""
    alphabet = "AB" if prng.next_int(2) == 0 else "ABCDEF"
    return {"a": letters(prng, alphabet, 0, 9), "b": letters(prng, alphabet, 0, 9)}


@generator("dynamic-programming/word-break")
def text_and_dictionary(prng: Prng) -> dict:
    """A text built from dictionary words, then sometimes spoiled by changing or adding a character."""
    alphabet = "ab" if prng.next_int(2) == 0 else "abc"
    words = []
    for _ in range(between(prng, 1, 5)):
        word = letters(prng, alphabet, 1, 4)
        if word not in words:
            words.append(word)
    text = "".join(words[prng.next_int(len(words))] for _ in range(between(prng, 0, 4)))
    spoil = prng.next_int(3)
    if spoil == 1:
        text += alphabet[prng.next_int(len(alphabet))]
    elif spoil == 2 and text:
        k = prng.next_int(len(text))
        text = text[:k] + alphabet[prng.next_int(len(alphabet))] + text[k + 1 :]
    return {"text": text[:14], "words": words}


@generator("dynamic-programming/egg-dropping")
def eggs_and_floors(prng: Prng) -> dict:
    return {"eggs": between(prng, 1, 4), "floors": between(prng, 0, 12)}


@generator("dynamic-programming/unbounded-knapsack")
def items_and_room(prng: Prng) -> dict:
    count = between(prng, 0, 5)
    return {
        "weights": [between(prng, 1, 7) for _ in range(count)],
        "values": [between(prng, 1, 30) for _ in range(count)],
        "capacity": between(prng, 0, 14),
    }


@generator("dynamic-programming/minimum-path-sum")
def cost_grid(prng: Prng) -> dict:
    rows = between(prng, 1, 6)
    cols = between(prng, 1, 6)
    values = [[between(prng, 0, 9) for _ in range(cols)] for _ in range(rows)]
    labels = {"row_labels": [str(r) for r in range(rows)], "col_labels": [str(c) for c in range(cols)]}
    return {"cost": {"values": values, **labels}}


@generator("dynamic-programming/catalan-numbers")
def pairs(prng: Prng) -> dict:
    n = between(prng, 0, 12)
    return {"n": n, "list": prng.next_int(min(n, 3) + 1)}
