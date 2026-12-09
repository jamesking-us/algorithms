from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, max_length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(prng.next_int(max_length + 1)))


@generator("dynamic-programming/longest-common-subsequence")
def two_strings(prng: Prng) -> dict:
    alphabet = "ACGT" if prng.next_int(2) == 0 else "ABCDEFGH"
    return {"a": random_string(prng, alphabet, 9), "b": random_string(prng, alphabet, 9)}
